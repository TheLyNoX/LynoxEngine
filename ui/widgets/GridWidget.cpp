#include "GridWidget.h"
#include "CanvasRenderer.h"
#include "../../simulation/SignalPropagator.h"
#include "../../simulation/FunctionRegistry.h"
#include "../../core/PinType.h"
#include <QPainter>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QMenu>
#include <QAction>
#include <QInputDialog>
#include <QMessageBox>
#include <QComboBox>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QColorDialog>
#include <QPolygonF>
#include <cmath>
#include <algorithm>

// ═══════════════════════════════════════════════════════════════
//  Constructors
// ═══════════════════════════════════════════════════════════════
static void initWidget(GridWidget* w) {
    w->setAcceptDrops(true);
    w->setMinimumSize(600, 400);
    w->setMouseTracking(true);
    w->setFocusPolicy(Qt::StrongFocus);
    w->setAttribute(Qt::WA_OpaquePaintEvent);
}

GridWidget::GridWidget(QWidget* parent)
    : QWidget(parent), currentFunction(nullptr)
{
    initWidget(this);
    m_quickPlace = new QuickPlacePopup(this);
    connect(m_quickPlace, &QuickPlacePopup::functionChosen,
            this, &GridWidget::onQuickPlaceChosen);
    connect(m_quickPlace, &QuickPlacePopup::cancelled, this, [this]{
        isConnecting = isReconnecting = snapActive = false;
        update();
    });
}

GridWidget::GridWidget(Function& functionRef, QWidget* parent)
    : QWidget(parent), currentFunction(&functionRef)
{
    initWidget(this);
    nodes       = functionRef.nodes;
    connections = functionRef.connections;
    viewOffset  = functionRef.viewOffset;
    zoomFactor  = functionRef.zoomFactor;
    if (zoomFactor < 0.1f) zoomFactor = 1.0f;

    m_quickPlace = new QuickPlacePopup(this);
    connect(m_quickPlace, &QuickPlacePopup::functionChosen,
            this, &GridWidget::onQuickPlaceChosen);
    connect(m_quickPlace, &QuickPlacePopup::cancelled, this, [this]{
        isConnecting = isReconnecting = snapActive = false;
        update();
    });
}

// ═══════════════════════════════════════════════════════════════
//  Update coalescing (perf)
//  Évite les redessins redondants lors de mouseMoveEvent rapides
// ═══════════════════════════════════════════════════════════════
void GridWidget::scheduleUpdate() {
    if (!m_updatePending) {
        m_updatePending = true;
        QMetaObject::invokeMethod(this, [this]{
            m_updatePending = false;
            QWidget::update();
        }, Qt::QueuedConnection);
    }
}

// ═══════════════════════════════════════════════════════════════
//  Coordinate helpers
// ═══════════════════════════════════════════════════════════════
QPointF GridWidget::toScene(const QPointF& vp) const {
    return CanvasRenderer::toScene(vp, viewOffset, zoomFactor);
}
QPointF GridWidget::toView(const QPointF& sp) const {
    return CanvasRenderer::toView(sp, viewOffset, zoomFactor);
}
QPointF GridWidget::mapToGrid(const QPointF& vp) const {
    QPointF sp = toScene(vp);
    return { std::floor(sp.x() / GRID_SIZE), std::floor(sp.y() / GRID_SIZE) };
}

// ═══════════════════════════════════════════════════════════════
//  Hit-testing
// ═══════════════════════════════════════════════════════════════
const Node* GridWidget::getNodeById(int id) const {
    for (const Node& n : nodes) if (n.id == id) return &n;
    return nullptr;
}
Node* GridWidget::getNodeByIdMut(int id) {
    for (Node& n : nodes) if (n.id == id) return &n;
    return nullptr;
}
const Node* GridWidget::getNodeAtPinScene(const QPointF& sp, bool isOutput, int& pinIdx) const {
    for (const Node& n : nodes) {
        int cnt = isOutput ? n.numOutputs : n.numInputs;
        for (int i = 0; i < cnt; ++i) {
            QPointF pp = isOutput ? CanvasRenderer::outputPinPos(n,i) : CanvasRenderer::inputPinPos(n,i);
            if (QLineF(sp, pp).length() <= PIN_RADIUS * 2.5) { pinIdx = i; return &n; }
        }
    }
    return nullptr;
}
int GridWidget::getNodeIndexAt(const QPointF& sp) const {
    for (int i = nodes.size()-1; i >= 0; --i) {
        const Node& n = nodes[i];
        QRectF r(n.x*GRID_SIZE, n.y*GRID_SIZE, n.width*GRID_SIZE, n.height*GRID_SIZE);
        if (r.contains(sp)) return i;
    }
    return -1;
}
bool GridWidget::findNearestPin(const QPointF& sp, bool isOutput,
                                int& outId, int& outPin, QPointF& outPos) const
{
    float best = SNAP_RADIUS_PX / zoomFactor;
    bool found = false;
    for (const Node& n : nodes) {
        if (n.id == connectFromNodeId) continue;
        int cnt = isOutput ? n.numOutputs : n.numInputs;
        for (int i = 0; i < cnt; ++i) {
            QPointF pp = isOutput ? CanvasRenderer::outputPinPos(n,i) : CanvasRenderer::inputPinPos(n,i);
            float d = float(QLineF(sp,pp).length());
            if (d < best) { best=d; outId=n.id; outPin=i; outPos=pp; found=true; }
        }
    }
    return found;
}
bool GridWidget::connectionHitTest(const Connection& c, const QPointF& sp, double thresh) const {
    const Node* from = getNodeById(c.fromNodeId);
    const Node* to   = getNodeById(c.toNodeId);
    if (!from || !to) return false;
    QPointF p0 = CanvasRenderer::outputPinPos(*from, c.fromOutputIndex);
    QPointF p3 = CanvasRenderer::inputPinPos (*to,   c.toInputIndex);
    float dx = std::abs(p3.x()-p0.x()) * 0.5f;
    QPointF p1 = p0+QPointF(dx,0), p2 = p3-QPointF(dx,0);
    for (int i = 0; i <= 40; ++i) {
        float t=float(i)/40, mt=1.f-t;
        QPointF pt = mt*mt*mt*p0+3*mt*mt*t*p1+3*mt*t*t*p2+t*t*t*p3;
        if (QLineF(pt,sp).length() <= thresh) return true;
    }
    return false;
}

// ═══════════════════════════════════════════════════════════════
//  Undo / Redo
// ═══════════════════════════════════════════════════════════════
void GridWidget::pushUndoState() {
    if (undoStack.size() >= MAX_UNDO) undoStack.removeFirst();
    undoStack.append({ nodes, connections });
    redoStack.clear();
}
void GridWidget::undo() {
    if (undoStack.isEmpty()) return;
    redoStack.append({ nodes, connections });
    nodes       = undoStack.last().nodes;
    connections = undoStack.last().connections;
    undoStack.removeLast();
    if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
    propagateSignals(); update();
}
void GridWidget::redo() {
    if (redoStack.isEmpty()) return;
    undoStack.append({ nodes, connections });
    nodes       = redoStack.last().nodes;
    connections = redoStack.last().connections;
    redoStack.removeLast();
    if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
    propagateSignals(); update();
}

// ═══════════════════════════════════════════════════════════════
//  View helpers
// ═══════════════════════════════════════════════════════════════
void GridWidget::fitToContent() {
    if (nodes.isEmpty()) { resetView(); return; }
    float minX=1e9,minY=1e9,maxX=-1e9,maxY=-1e9;
    for (const Node& n : nodes) {
        minX=std::min(minX,float(n.x*GRID_SIZE));
        minY=std::min(minY,float(n.y*GRID_SIZE));
        maxX=std::max(maxX,float((n.x+n.width)*GRID_SIZE));
        maxY=std::max(maxY,float((n.y+n.height)*GRID_SIZE));
    }
    const float m=80.f;
    float cw=width(), ch=height();
    zoomFactor = std::clamp(std::min(cw/(maxX-minX+2*m), ch/(maxY-minY+2*m)), 0.2f, 3.0f);
    viewOffset = QPointF((cw-(maxX+minX)*zoomFactor)/2.0, (ch-(maxY+minY)*zoomFactor)/2.0);
    if (currentFunction) { currentFunction->zoomFactor=zoomFactor; currentFunction->viewOffset=viewOffset; }
    update();
}
void GridWidget::resetView() {
    zoomFactor=1.0f; viewOffset={80,80};
    if (currentFunction) { currentFunction->zoomFactor=zoomFactor; currentFunction->viewOffset=viewOffset; }
    update();
}

// ═══════════════════════════════════════════════════════════════
//  Node management
// ═══════════════════════════════════════════════════════════════
void GridWidget::addNode(const Node& node) {
    pushUndoState();
    nodes.append(node);
    rebuildLut();
    propagateSignals(); update();
}
void GridWidget::removeSelectedNodes() {
    QSet<int> ids;
    for (const Node& n : nodes)
        if (n.isSelected && n.functionId!=FN_INPUT && n.functionId!=FN_OUTPUT)
            ids.insert(n.id);
    if (ids.isEmpty()) return;
    pushUndoState();
    connections.erase(std::remove_if(connections.begin(), connections.end(),
        [&](const Connection& c){ return ids.contains(c.fromNodeId)||ids.contains(c.toNodeId); }),
        connections.end());
    nodes.erase(std::remove_if(nodes.begin(), nodes.end(),
        [&](const Node& n){ return ids.contains(n.id); }), nodes.end());
    if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
    rebuildLut();
    propagateSignals(); update();
}
void GridWidget::updateNodesForFunction(const Function& upd) {
    if (currentFunction && upd.functionId==currentFunction->functionId) {
        nodes=upd.nodes; connections=upd.connections;
        viewOffset=upd.viewOffset; zoomFactor=upd.zoomFactor;
    }
    for (Node& n : nodes) {
        if (n.functionId==upd.functionId) {
            n.name=upd.name; n.color=upd.color;
            n.numInputs=upd.numInputs; n.numOutputs=upd.numOutputs;
            n.inputSignals.resize(n.numInputs,false);
            n.outputSignals.resize(n.numOutputs,false);
            n.inputBusValues.resize(n.numInputs,0);
            n.outputBusValues.resize(n.numOutputs,0);
            n.inputPinTypes=upd.inputPinTypes;
            n.outputPinTypes=upd.outputPinTypes;
            n.height=std::max(upd.numInputs,upd.numOutputs); n.width=2;
        }
    }
    // Supprimer les connexions devenues invalides (index hors bornes ou type incompatible)
    connections.erase(std::remove_if(connections.begin(), connections.end(),
        [&](const Connection& c){
            const Node* f=getNodeById(c.fromNodeId);
            const Node* t=getNodeById(c.toNodeId);
            if (!f||!t||c.fromOutputIndex>=f->numOutputs||c.toInputIndex>=t->numInputs)
                return true;
            return f->outputType(c.fromOutputIndex) != t->inputType(c.toInputIndex);
        }), connections.end());
    // Synchroniser la copie dans currentFunction si on est dans un graphe parent
    if (currentFunction && upd.functionId!=currentFunction->functionId) {
        currentFunction->nodes=nodes;
        currentFunction->connections=connections;
    }
    propagateSignals(); update();
}
void GridWidget::removeNodesForFunction(int fid) {
    nodes.erase(std::remove_if(nodes.begin(), nodes.end(),
        [fid](const Node& n){ return n.functionId==fid; }), nodes.end());
    update();
}

// ═══════════════════════════════════════════════════════════════
//  Copy / Paste
// ═══════════════════════════════════════════════════════════════
void GridWidget::copySelectedNodes() {
    clipboard.clear(); clipboardConns.clear();
    QSet<int> ids;
    for (const Node& n : nodes) if (n.isSelected) { clipboard.append(n); ids.insert(n.id); }
    for (const Connection& c : connections)
        if (ids.contains(c.fromNodeId)&&ids.contains(c.toNodeId)) clipboardConns.append(c);
}
void GridWidget::pasteNodes() {
    if (clipboard.isEmpty()) return;
    pushUndoState();
    for (Node& n : nodes) n.isSelected=false;
    QMap<int,int> idMap;
    for (const Node& n : clipboard) {
        Node nn=n; nn.id=FunctionRegistry::instance().nextNodeId();
        nn.x+=2; nn.y+=2; nn.isSelected=true;
        idMap[n.id]=nn.id; nodes.append(nn);
    }
    for (const Connection& c : clipboardConns) {
        if (idMap.contains(c.fromNodeId)&&idMap.contains(c.toNodeId)) {
            Connection nc=c;
            nc.fromNodeId=idMap[c.fromNodeId]; nc.toNodeId=idMap[c.toNodeId];
            nc.active=false; connections.append(nc);
        }
    }
    if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
    propagateSignals(); update();
}

// ═══════════════════════════════════════════════════════════════
//  Signal propagation (delegates)
// ═══════════════════════════════════════════════════════════════
void GridWidget::rebuildLut() {
    m_lut.rebuild(nodes, connections);
    // Rebuild aussi les caches de toutes les fonctions du registre
    for (Function& f : FunctionRegistry::instance().functions())
        f.rebuildCache();
}

void GridWidget::propagateSignals() {
    SignalPropagator::propagate(nodes, connections, 100, &m_lut);
    if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
}

void GridWidget::onClockTick() {
    if (SignalPropagator::tickClock(nodes, connections, &m_lut)) {
        if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
        update();
    }
}

// ═══════════════════════════════════════════════════════════════
//  Paint (delegates to CanvasRenderer)
// ═══════════════════════════════════════════════════════════════
void GridWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);

    CanvasRenderState state;
    state.snapActive         = snapActive;
    state.snapToNodeId       = snapToNodeId;
    state.snapToPinIndex     = snapToPinIndex;
    state.snapToIsOutput     = snapToIsOutput;
    state.snapPinPos         = snapPinPos;
    state.hoveredNodeId      = hoveredNodeId;
    state.hoveredPinIndex    = hoveredPinIndex;
    state.hoveredPinOutput   = hoveredPinOutput;
    state.isConnecting       = isConnecting;
    state.isReconnecting     = isReconnecting;
    state.connectionStartPos = connectionStartPos;
    state.currentMouseScenePos = toScene(currentMousePos);
    state.isSelecting        = isSelecting;
    state.selectionStart     = toScene(selectionStart);
    state.selectionEnd       = toScene(selectionEnd);

    CanvasRenderer::render(p, rect(), nodes, connections, viewOffset, zoomFactor, state);
}

// ═══════════════════════════════════════════════════════════════
//  Drag & Drop
// ═══════════════════════════════════════════════════════════════
void GridWidget::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasFormat("application/x-qabstractitemmodeldatalist"))
        e->acceptProposedAction();
    else e->ignore();
}
void GridWidget::dropEvent(QDropEvent* e) {
    if (!e->mimeData()->hasFormat("application/x-qabstractitemmodeldatalist")) { e->ignore(); return; }
    QByteArray data = e->mimeData()->data("application/x-qabstractitemmodeldatalist");
    QDataStream stream(&data, QIODevice::ReadOnly);
    while (!stream.atEnd()) {
        int row,col; QMap<int,QVariant> roles;
        stream >> row >> col >> roles;
        QString text = roles.value(Qt::DisplayRole).toString();
        emit nodeDropped(text, mapToGrid(e->position().toPoint()));
    }
    e->acceptProposedAction();
}

// ═══════════════════════════════════════════════════════════════
//  Quick Place
// ═══════════════════════════════════════════════════════════════
void GridWidget::showQuickPlace(bool fromConnection) {
    QPointF vc(width()/2.0, height()/2.0);
    m_quickPlace->showAt(toScene(vc), vc, fromConnection,
                         connectFromNodeId, connectFromOutputIndex,
                         connectFromIsInput, connectFromInputIndex);
}

void GridWidget::onQuickPlaceChosen(const QString& funcName, const QPointF& scenePos,
                                    bool autoConnect, int fromNodeId, int fromOutputIndex,
                                    bool fromInput, int fromInputIndex)
{
    const Function* fn = FunctionRegistry::instance().findById(0);
    fn = nullptr;
    for (const Function& f : FunctionRegistry::instance().functions())
        if (f.name==funcName) { fn=&f; break; }
    if (!fn) return;

    if (currentFunction && fn->functionId==currentFunction->functionId) {
        emit statusMessage(tr("Impossible : récursion interdite")); isConnecting=snapActive=false; return;
    }

    Node node;
    node.id         = FunctionRegistry::instance().nextNodeId();
    node.functionId = fn->functionId;
    node.name       = fn->name;
    node.color      = fn->color;
    node.numInputs  = fn->numInputs;
    node.numOutputs = fn->numOutputs;
    node.x          = int(scenePos.x()/GRID_SIZE);
    node.y          = int(scenePos.y()/GRID_SIZE);
    node.width      = (fn->functionId==FN_REROUTE||fn->functionId==FN_LAMP||
                       fn->functionId==FN_CONSTANT||fn->functionId==FN_SWITCH||
                       fn->functionId==FN_CLOCK) ? 1 : 2;
    node.height     = std::max(1, std::max(fn->numInputs, fn->numOutputs));
    node.inputSignals.fill(false, node.numInputs);
    node.outputSignals.fill(false, node.numOutputs);
    node.inputBusValues.fill(0, node.numInputs);
    node.outputBusValues.fill(0, node.numOutputs);

    // Copier les types de pins depuis le template Function
    // (crucial pour PACK, UNPACK et tout nœud avec des pins non-Bit1)
    if (fn->inputPinTypes.size() == node.numInputs)
        node.inputPinTypes = fn->inputPinTypes;
    else
        node.inputPinTypes.fill(PinTypeId::Bit1, node.numInputs);

    if (fn->outputPinTypes.size() == node.numOutputs)
        node.outputPinTypes = fn->outputPinTypes;
    else
        node.outputPinTypes.fill(PinTypeId::Bit1, node.numOutputs);

    pushUndoState();
    nodes.append(node);

    if (autoConnect && fromNodeId>=0) {
        if (!fromInput && node.numInputs>0) {
            int freeIn=-1;
            for (int i=0; i<node.numInputs; ++i) {
                bool taken=std::any_of(connections.begin(),connections.end(),
                    [&](const Connection& c){ return c.toNodeId==node.id&&c.toInputIndex==i; });
                if (!taken) { freeIn=i; break; }
            }
            if (freeIn>=0) {
                connections.erase(std::remove_if(connections.begin(),connections.end(),
                    [&](const Connection& c){ return c.toNodeId==node.id&&c.toInputIndex==freeIn; }),
                    connections.end());
                Connection c; c.fromNodeId=fromNodeId; c.fromOutputIndex=fromOutputIndex;
                c.toNodeId=node.id; c.toInputIndex=freeIn;
                Node* fromNode = getNodeByIdMut(fromNodeId);
                c.pinType = fromNode ? fromNode->outputType(fromOutputIndex) : PinTypeId::Bit1;
                connections.append(c);
                emit statusMessage(tr("Connexion créée automatiquement"));
            }
        } else if (fromInput && node.numOutputs>0) {
            connections.erase(std::remove_if(connections.begin(),connections.end(),
                [&](const Connection& c){ return c.toNodeId==fromNodeId&&c.toInputIndex==fromInputIndex; }),
                connections.end());
            Connection c; c.fromNodeId=node.id; c.fromOutputIndex=0;
            c.toNodeId=fromNodeId; c.toInputIndex=fromInputIndex;
            c.pinType = node.outputType(0);
            connections.append(c);
            emit statusMessage(tr("Connexion créée automatiquement"));
        }
    }

    isConnecting=isReconnecting=snapActive=false;
    if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
    propagateSignals(); update();
}

// ═══════════════════════════════════════════════════════════════
//  Keyboard
// ═══════════════════════════════════════════════════════════════
void GridWidget::keyPressEvent(QKeyEvent* e) {
    if (e->matches(QKeySequence::Copy))   { copySelectedNodes(); return; }
    if (e->matches(QKeySequence::Paste))  { pasteNodes(); return; }
    if (e->matches(QKeySequence::Undo))   { undo(); return; }
    if (e->matches(QKeySequence::Redo))   { redo(); return; }
    if (e->key()==Qt::Key_Delete||e->key()==Qt::Key_Backspace) { removeSelectedNodes(); return; }
    if (e->key()==Qt::Key_F)    { fitToContent(); return; }
    if (e->key()==Qt::Key_Home||e->key()==Qt::Key_0) { resetView(); return; }
    if (e->key()==Qt::Key_A && e->modifiers()&Qt::ControlModifier) {
        for (Node& n : nodes) {
            n.isSelected = true;
        }
        update();
        return;
    }
    if (e->key()==Qt::Key_Escape) {
        isConnecting=isReconnecting=snapActive=false;
        for (Node& n : nodes) n.isSelected=false;
        m_quickPlace->hide(); update(); return;
    }
    if (e->key()==Qt::Key_Tab||e->key()==Qt::Key_Space) { showQuickPlace(false); return; }
}

// ═══════════════════════════════════════════════════════════════
//  Mouse Press
// ═══════════════════════════════════════════════════════════════
void GridWidget::mousePressEvent(QMouseEvent* e) {
    setFocus();
    QPointF sp = toScene(e->pos());

    if (e->button()==Qt::LeftButton) {
        // Ctrl+click on wire endpoint → reconnect
        if (e->modifiers()&Qt::ControlModifier) {
            float thresh = SNAP_RADIUS_PX/zoomFactor;
            for (int i=0; i<connections.size(); ++i) {
                const Connection& c = connections[i];
                const Node* from=getNodeById(c.fromNodeId);
                const Node* to  =getNodeById(c.toNodeId);
                if (!from||!to) continue;
                QPointF op=CanvasRenderer::outputPinPos(*from,c.fromOutputIndex);
                QPointF ip=CanvasRenderer::inputPinPos (*to,  c.toInputIndex);
                if (QLineF(sp,op).length()<thresh) {
                    pushUndoState(); isReconnecting=true; reconnectConnIndex=i;
                    reconnectFromOutput=true; connectionStartPos=ip; currentMousePos=e->pos();
                    snapActive=false; return;
                }
                if (QLineF(sp,ip).length()<thresh) {
                    pushUndoState(); isReconnecting=true; reconnectConnIndex=i;
                    reconnectFromOutput=false; connectionStartPos=op; currentMousePos=e->pos();
                    snapActive=false; return;
                }
            }
        }
        // Start connection from output pin
        int pinIdx;
        const Node* fromNode=getNodeAtPinScene(sp, true, pinIdx);
        if (fromNode) {
            isConnecting=true; connectFromIsInput=false;
            connectFromNodeId=fromNode->id; connectFromOutputIndex=pinIdx; connectFromInputIndex=-1;
            connectionStartPos=CanvasRenderer::outputPinPos(*fromNode,pinIdx);
            currentMousePos=e->pos(); snapActive=false; update(); return;
        }
        // Start connection from input pin
        {
            int ipIdx;
            const Node* inNode=getNodeAtPinScene(sp,false,ipIdx);
            if (inNode) {
                QPointF pinPos=CanvasRenderer::inputPinPos(*inNode,ipIdx);
                QPointF vp=toView(pinPos);
                if (QLineF(e->pos(),vp).length()<=PIN_RADIUS*2.5*zoomFactor) {
                    isConnecting=true; connectFromIsInput=true;
                    connectFromNodeId=inNode->id; connectFromInputIndex=ipIdx; connectFromOutputIndex=-1;
                    connectionStartPos=pinPos; currentMousePos=e->pos(); snapActive=false; update(); return;
                }
            }
        }
        int idx=getNodeIndexAt(sp);
        if (idx>=0) {
            Node& hit=nodes[idx];
            if (e->modifiers()&Qt::ControlModifier) hit.isSelected=!hit.isSelected;
            else { if (!hit.isSelected) { for (Node& n : nodes) n.isSelected=false; hit.isSelected=true; } }
            dragging=true; dragStartPos=e->pos();
            selectedNodeStartPositions.clear();
            for (const Node& n : nodes)
                if (n.isSelected) selectedNodeStartPositions[n.id]=QPointF(n.x*GRID_SIZE,n.y*GRID_SIZE);
            update(); return;
        }
        if (!(e->modifiers()&Qt::ControlModifier)) for (Node& n : nodes) n.isSelected=false;
        isSelecting=true; selectionStart=selectionEnd=e->pos();
    } else if (e->button()==Qt::MiddleButton||e->button()==Qt::RightButton) {
        isPanning=true; lastPanPos=e->pos(); setCursor(Qt::ClosedHandCursor);
    }
    update();
}

// ═══════════════════════════════════════════════════════════════
//  Mouse Move
// ═══════════════════════════════════════════════════════════════
void GridWidget::mouseMoveEvent(QMouseEvent* e) {
    currentMousePos=e->pos();
    hoveredNodeId=-1; hoveredPinIndex=-1;
    int pi;
    const Node* pn=getNodeAtPinScene(toScene(e->pos()),true,pi);
    if (pn) { hoveredNodeId=pn->id; hoveredPinIndex=pi; hoveredPinOutput=true; setCursor(Qt::CrossCursor); }
    else {
        pn=getNodeAtPinScene(toScene(e->pos()),false,pi);
        if (pn) { hoveredNodeId=pn->id; hoveredPinIndex=pi; hoveredPinOutput=false; setCursor(Qt::CrossCursor); }
        else if (!isPanning&&!dragging) setCursor(Qt::ArrowCursor);
    }

    if (isConnecting||isReconnecting) {
        QPointF sp=toScene(e->pos());
        int sId=-1,sPi=-1; QPointF sPos;
        bool lookForOutput = isConnecting ? connectFromIsInput : reconnectFromOutput;
        if (findNearestPin(sp,lookForOutput,sId,sPi,sPos)) {
            snapActive=true; snapToNodeId=sId; snapToPinIndex=sPi;
            snapToIsOutput=lookForOutput; snapPinPos=sPos; setCursor(Qt::CrossCursor);
        } else snapActive=false;
    }

    if (isPanning&&(e->buttons()&(Qt::RightButton|Qt::MiddleButton))) {
        viewOffset+=e->pos()-lastPanPos; lastPanPos=e->pos();
        if (currentFunction) currentFunction->viewOffset=viewOffset;
    } else if (dragging&&(e->buttons()&Qt::LeftButton)) {
        QPointF delta=(e->pos()-dragStartPos)/zoomFactor;
        for (Node& n : nodes) {
            if (!n.isSelected) continue;
            QPointF start=selectedNodeStartPositions.value(n.id);
            n.x=int(start.x()+delta.x())/GRID_SIZE;
            n.y=int(start.y()+delta.y())/GRID_SIZE;
        }
    } else if (isSelecting) {
        selectionEnd=e->pos();
    }
    if (currentFunction&&dragging) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
    scheduleUpdate();
}

// ═══════════════════════════════════════════════════════════════
//  Mouse Release
// ═══════════════════════════════════════════════════════════════
void GridWidget::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button()==Qt::RightButton||e->button()==Qt::MiddleButton) {
        isPanning=false; setCursor(Qt::ArrowCursor);
    }
    if (dragging) {
        dragging=false;
        if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
        propagateSignals();
    }
    if (isReconnecting&&e->button()==Qt::LeftButton) {
        if (reconnectConnIndex>=0&&reconnectConnIndex<connections.size()) {
            Connection& rc=connections[reconnectConnIndex];
            if (snapActive) {
                if (reconnectFromOutput) { rc.fromNodeId=snapToNodeId; rc.fromOutputIndex=snapToPinIndex; }
                else {
                    connections.erase(std::remove_if(connections.begin(),connections.end(),
                        [&](const Connection& c){ return &c!=&connections[reconnectConnIndex]&&
                            c.toNodeId==snapToNodeId&&c.toInputIndex==snapToPinIndex; }),connections.end());
                    rc.toNodeId=snapToNodeId; rc.toInputIndex=snapToPinIndex;
                }
                // Mettre à jour le pinType selon le nouveau nœud source
                {
                    Node* fromNode = getNodeByIdMut(rc.fromNodeId);
                    if (fromNode) rc.pinType = fromNode->outputType(rc.fromOutputIndex);
                }
                if (currentFunction) currentFunction->connections=connections;
                rebuildLut();
                propagateSignals(); emit statusMessage(tr("Connexion rebanchée"));
            } else {
                connections.removeAt(reconnectConnIndex);
                if (currentFunction) currentFunction->connections=connections;
                rebuildLut();
                propagateSignals();
            }
        }
        isReconnecting=snapActive=false; update(); return;
    }
    if (isConnecting&&e->button()==Qt::LeftButton) {
        bool connected=false;
        if (connectFromIsInput) {
            int outPi; const Node* toNode=nullptr;
            if (snapActive&&snapToIsOutput) { toNode=getNodeById(snapToNodeId); outPi=snapToPinIndex; }
            else toNode=getNodeAtPinScene(toScene(e->pos()),true,outPi);
            if (toNode&&toNode->id!=connectFromNodeId) {
                // Vérification de compatibilité de type
                PinType outType = toNode->outputType(outPi);
                PinType inType  = getNodeById(connectFromNodeId)
                                  ? getNodeById(connectFromNodeId)->inputType(connectFromInputIndex)
                                  : PinTypeId::Bit1;
                // ── Auto-typage ─────────────────────────────────────────────
                // On branche sur l'ENTRÉE d'un nœud depuis-input.
                // Le nœud "destination" ici est connectFromNodeId (on vient de son entrée).
                if (outType != inType) {
                    Node* target = getNodeByIdMut(connectFromNodeId);
                    if (target) {
                        bool adapted = false;
                        // REROUTE : toutes sorties libres → on adapte tout
                        if (target->functionId == FN_REROUTE) {
                            bool outputsFree = std::none_of(connections.begin(), connections.end(),
                                [&](const Connection& c){ return c.fromNodeId == target->id; });
                            if (outputsFree) {
                                target->inputPinTypes.resize(1, PinTypeId::Bit1);
                                target->inputPinTypes[0] = outType;
                                target->outputPinTypes.fill(outType, target->numOutputs);
                                for (Connection& c : connections)
                                    if (c.toNodeId==target->id||c.fromNodeId==target->id) c.pinType=outType;
                                adapted = true;
                            }
                        }
                        // UNPACK : entrée bus (pin 0) — sorties toutes libres
                        else if (target->functionId == FN_UNPACK && connectFromInputIndex == 0) {
                            bool outputsFree = std::none_of(connections.begin(), connections.end(),
                                [&](const Connection& c){ return c.fromNodeId == target->id; });
                            if (outputsFree) {
                                int bits = PinTypeRegistry::instance().bitWidth(outType);
                                target->inputPinTypes.resize(1); target->inputPinTypes[0] = outType;
                                target->numOutputs = bits;
                                target->outputPinTypes.fill(PinTypeId::Bit1, bits);
                                target->outputSignals.resize(bits, false);
                                target->outputBusValues.resize(bits, 0);
                                target->height = std::max(1, bits);
                                adapted = true;
                            }
                        }
                        // REGISTER : pin DATA (index 1) — sortie Q libre
                        else if (target->functionId == FN_REGISTER && connectFromInputIndex == 1) {
                            bool qFree = std::none_of(connections.begin(), connections.end(),
                                [&](const Connection& c){ return c.fromNodeId == target->id && c.fromOutputIndex == 0; });
                            if (qFree && outType != PinTypeId::Bit1) {
                                int bits = PinTypeRegistry::instance().bitWidth(outType);
                                target->registerBusWidth = bits;
                                target->inputPinTypes.resize(target->numInputs, PinTypeId::Bit1);
                                target->inputPinTypes[1] = outType;
                                target->outputPinTypes.resize(target->numOutputs, PinTypeId::Bit1);
                                target->outputPinTypes[0] = outType;
                                for (Connection& c : connections)
                                    if (c.toNodeId==target->id && c.toInputIndex==1) c.pinType=outType;
                                adapted = true;
                            }
                        }
                        if (adapted) inType = outType;
                    }
                }
                if (outType != inType) {
                    emit statusMessage(tr("Types incompatibles : %1 → %2")
                        .arg(pinTypeName(outType)).arg(pinTypeName(inType)));
                    isConnecting=snapActive=false; connectFromNodeId=-1; update(); return;
                }
                pushUndoState();
                connections.erase(std::remove_if(connections.begin(),connections.end(),
                    [&](const Connection& c){ return c.toNodeId==connectFromNodeId&&c.toInputIndex==connectFromInputIndex; }),connections.end());
                Connection c; c.fromNodeId=toNode->id; c.fromOutputIndex=outPi;
                c.toNodeId=connectFromNodeId; c.toInputIndex=connectFromInputIndex;
                c.pinType = outType;
                connections.append(c);
                if (currentFunction) currentFunction->connections=connections;
                rebuildLut();
                propagateSignals(); emit statusMessage(tr("Connexion créée")); connected=true;
            }
        } else {
            int inPi; const Node* toNode=nullptr;
            if (snapActive&&!snapToIsOutput) { toNode=getNodeById(snapToNodeId); inPi=snapToPinIndex; }
            else toNode=getNodeAtPinScene(toScene(e->pos()),false,inPi);
            if (toNode&&connectFromNodeId>=0&&toNode->id!=connectFromNodeId) {
                // Vérification de compatibilité de type
                PinType outType = getNodeById(connectFromNodeId)
                                  ? getNodeById(connectFromNodeId)->outputType(connectFromOutputIndex)
                                  : PinTypeId::Bit1;
                PinType inType  = toNode->inputType(inPi);
                // ── Auto-typage ─────────────────────────────────────────────
                // On branche depuis une SORTIE vers l'entrée d'un nœud.
                if (outType != inType) {
                    Node* target = const_cast<Node*>(toNode);
                    if (target) {
                        bool adapted = false;
                        // REROUTE : toutes sorties libres → on adapte tout
                        if (target->functionId == FN_REROUTE) {
                            bool outputsFree = std::none_of(connections.begin(), connections.end(),
                                [&](const Connection& c){ return c.fromNodeId == target->id; });
                            if (outputsFree) {
                                target->inputPinTypes.resize(1, PinTypeId::Bit1);
                                target->inputPinTypes[0] = outType;
                                target->outputPinTypes.fill(outType, target->numOutputs);
                                for (Connection& c : connections)
                                    if (c.toNodeId==target->id||c.fromNodeId==target->id) c.pinType=outType;
                                adapted = true;
                            }
                        }
                        // UNPACK : entrée bus (pin 0) — sorties toutes libres
                        else if (target->functionId == FN_UNPACK && inPi == 0) {
                            bool outputsFree = std::none_of(connections.begin(), connections.end(),
                                [&](const Connection& c){ return c.fromNodeId == target->id; });
                            if (outputsFree) {
                                int bits = PinTypeRegistry::instance().bitWidth(outType);
                                target->inputPinTypes.resize(1); target->inputPinTypes[0] = outType;
                                target->numOutputs = bits;
                                target->outputPinTypes.fill(PinTypeId::Bit1, bits);
                                target->outputSignals.resize(bits, false);
                                target->outputBusValues.resize(bits, 0);
                                target->height = std::max(1, bits);
                                adapted = true;
                            }
                        }
                        // REGISTER : pin DATA (index 1) — sortie Q libre
                        else if (target->functionId == FN_REGISTER && inPi == 1) {
                            bool qFree = std::none_of(connections.begin(), connections.end(),
                                [&](const Connection& c){ return c.fromNodeId == target->id && c.fromOutputIndex == 0; });
                            if (qFree && outType != PinTypeId::Bit1) {
                                int bits = PinTypeRegistry::instance().bitWidth(outType);
                                target->registerBusWidth = bits;
                                target->inputPinTypes.resize(target->numInputs, PinTypeId::Bit1);
                                target->inputPinTypes[1] = outType;
                                target->outputPinTypes.resize(target->numOutputs, PinTypeId::Bit1);
                                target->outputPinTypes[0] = outType;
                                for (Connection& c : connections)
                                    if (c.toNodeId==target->id && c.toInputIndex==1) c.pinType=outType;
                                adapted = true;
                            }
                        }
                        if (adapted) inType = outType;
                    }
                }
                // ── Auto-typage côté SOURCE ──────────────────────────────────
                // On part d'une sortie de PACK ou de Q d'un REGISTER → on adapte
                // le nœud source si son entrée (bus) n'est pas encore branchée.
                if (outType != inType) {
                    Node* src = getNodeByIdMut(connectFromNodeId);
                    if (src) {
                        bool adapted = false;
                        // PACK : sortie bus (pin 0) — entrées toutes libres
                        if (src->functionId == FN_PACK && connectFromOutputIndex == 0) {
                            bool inputsFree = std::none_of(connections.begin(), connections.end(),
                                [&](const Connection& c){ return c.toNodeId == src->id; });
                            if (inputsFree) {
                                int bits = PinTypeRegistry::instance().bitWidth(inType);
                                src->outputPinTypes.resize(1); src->outputPinTypes[0] = inType;
                                src->numInputs = bits;
                                src->inputPinTypes.fill(PinTypeId::Bit1, bits);
                                src->inputSignals.resize(bits, false);
                                src->inputBusValues.resize(bits, 0);
                                src->height = std::max(1, bits);
                                adapted = true;
                            }
                        }
                        // REGISTER : sortie Q (pin 0) — entrée DATA libre
                        else if (src->functionId == FN_REGISTER && connectFromOutputIndex == 0) {
                            bool dataFree = std::none_of(connections.begin(), connections.end(),
                                [&](const Connection& c){ return c.toNodeId == src->id && c.toInputIndex == 1; });
                            if (dataFree && inType != PinTypeId::Bit1) {
                                int bits = PinTypeRegistry::instance().bitWidth(inType);
                                src->registerBusWidth = bits;
                                src->inputPinTypes.resize(src->numInputs, PinTypeId::Bit1);
                                src->inputPinTypes[1] = inType;
                                src->outputPinTypes.resize(src->numOutputs, PinTypeId::Bit1);
                                src->outputPinTypes[0] = inType;
                                for (Connection& c : connections)
                                    if (c.fromNodeId==src->id && c.fromOutputIndex==0) c.pinType=inType;
                                adapted = true;
                            }
                        }
                        if (adapted) outType = inType;
                    }
                }
                if (outType != inType) {
                    emit statusMessage(tr("Types incompatibles : %1 → %2")
                        .arg(pinTypeName(outType)).arg(pinTypeName(inType)));
                    isConnecting=snapActive=false; connectFromNodeId=-1; update(); return;
                }
                pushUndoState();
                connections.erase(std::remove_if(connections.begin(),connections.end(),
                    [&](const Connection& c){ return c.toNodeId==toNode->id&&c.toInputIndex==inPi; }),connections.end());
                Connection c; c.fromNodeId=connectFromNodeId; c.fromOutputIndex=connectFromOutputIndex;
                c.toNodeId=toNode->id; c.toInputIndex=inPi;
                c.pinType = outType;
                connections.append(c);
                if (currentFunction) currentFunction->connections=connections;
                rebuildLut();
                propagateSignals(); emit statusMessage(tr("Connexion créée")); connected=true;
            }
        }
        if (!connected) {
            QPointF sp=toScene(e->pos());
            int sId=connectFromNodeId, sOut=connectFromOutputIndex;
            bool sIn=connectFromIsInput; int sInIdx=connectFromInputIndex;
            isConnecting=snapActive=false;
            m_quickPlace->showAt(sp,e->pos(),true,sId,sOut,sIn,sInIdx);
        } else { isConnecting=snapActive=false; connectFromNodeId=-1; }
    }
    if (isSelecting&&e->button()==Qt::LeftButton) {
        isSelecting=false;
        QRectF sr=QRectF(toScene(selectionStart),toScene(selectionEnd)).normalized();
        for (Node& n : nodes) {
            QRectF nr(n.x*GRID_SIZE,n.y*GRID_SIZE,n.width*GRID_SIZE,n.height*GRID_SIZE);
            if (e->modifiers()&Qt::ControlModifier) n.isSelected=n.isSelected||sr.intersects(nr);
            else n.isSelected=sr.intersects(nr);
        }
        propagateSignals();
    }
    update();
}

// ═══════════════════════════════════════════════════════════════
//  Double Click
// ═══════════════════════════════════════════════════════════════
void GridWidget::mouseDoubleClickEvent(QMouseEvent* e) {
    QPointF sp=toScene(e->pos());
    double thresh=8.0/zoomFactor;
    for (int i=0; i<connections.size(); ++i) {
        if (connectionHitTest(connections[i],sp,thresh)) {
            pushUndoState(); connections.removeAt(i);
            rebuildLut();
            propagateSignals(); update(); return;
        }
    }
    int idx=getNodeIndexAt(sp);
    if (idx>=0) {
        Node& n=nodes[idx];
        if (n.functionId==FN_CONSTANT||n.functionId==FN_SWITCH) {
            n.state=!n.state;
            if (!n.outputPinTypes.isEmpty() && n.outputPinTypes[0] != PinTypeId::Bit1) {
                // bus mode: don't toggle, open value editor instead
                n.state = (n.counter != 0);
            }
            propagateSignals(); update();
        } else if (n.functionId==FN_INPUT) {
            // Inline rename on double-click
            bool ok;
            QString newName = QInputDialog::getText(this, "Renommer le pin",
                "Nom du pin :", QLineEdit::Normal, n.name, &ok);
            if (ok && !newName.trimmed().isEmpty()) {
                pushUndoState(); n.name = newName.trimmed();
                if (currentFunction) currentFunction->nodes = nodes;
                update();
            }
        } else if (n.functionId==FN_OUTPUT) {
            bool ok;
            QString newName = QInputDialog::getText(this, "Renommer le pin",
                "Nom du pin :", QLineEdit::Normal, n.name, &ok);
            if (ok && !newName.trimmed().isEmpty()) {
                pushUndoState(); n.name = newName.trimmed();
                if (currentFunction) currentFunction->nodes = nodes;
                update();
            }
        } else if (n.functionId==FN_REROUTE) {
            // Choisir le type du reroute
            QDialog dlg(this);
            dlg.setWindowTitle("Type du Reroute");
            auto* lay  = new QFormLayout(&dlg);
            auto* cb   = new QComboBox(&dlg);
            PinType cur = n.inputType(0);
            int selIdx = 0;
            const auto& allTypes = PinTypeRegistry::instance().all();
            for (int ti = 0; ti < allTypes.size(); ++ti) {
                cb->addItem(QString("%1 (%2-bit)").arg(allTypes[ti].name).arg(allTypes[ti].bits),
                            static_cast<int>(allTypes[ti].id));
                if (allTypes[ti].id == cur) selIdx = ti;
            }
            cb->setCurrentIndex(selIdx);
            auto* nOutSpin = new QSpinBox(&dlg);
            nOutSpin->setRange(1, 16); nOutSpin->setValue(n.numOutputs);
            lay->addRow("Type :", cb);
            lay->addRow("Sorties (fan-out) :", nOutSpin);
            auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel, &dlg);
            lay->addRow(btns);
            connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
            connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
            if (dlg.exec() == QDialog::Accepted) {
                PinType pt = static_cast<quint8>(cb->currentData().toInt());
                int nOut   = nOutSpin->value();
                pushUndoState();
                n.inputPinTypes.resize(1, PinTypeId::Bit1);
                n.inputPinTypes[0]  = pt;
                n.numOutputs = nOut;
                n.outputPinTypes.fill(pt, nOut);
                n.outputSignals.resize(nOut, false);
                n.outputBusValues.resize(nOut, 0);
                n.height = std::max(1, nOut);
                // remove stale outbound connections
                connections.erase(std::remove_if(connections.begin(), connections.end(),
                    [&](const Connection& c){ return c.fromNodeId==n.id && c.fromOutputIndex>=nOut; }),
                    connections.end());
                for (Connection& c : connections)
                    if (c.toNodeId == n.id || c.fromNodeId == n.id) c.pinType = pt;
                if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
                rebuildLut(); propagateSignals(); update();
            }
        } else if (n.functionId==FN_PACK||n.functionId==FN_UNPACK) {
            // Change bus type
            QDialog dlg(this);
            dlg.setWindowTitle(n.functionId==FN_PACK ? "Type PACK" : "Type UNPACK");
            auto* lay = new QFormLayout(&dlg);
            auto* cb  = new QComboBox(&dlg);
            PinType cur = (n.functionId==FN_PACK) ? n.outputType(0) : n.inputType(0);
            int selIdx = 0;
            const auto& allTypes = PinTypeRegistry::instance().all();
            for (int ti = 0; ti < allTypes.size(); ++ti) {
                if (allTypes[ti].bits <= 1) continue;  // skip Bit1
                cb->addItem(QString("%1 (%2-bit)").arg(allTypes[ti].name).arg(allTypes[ti].bits),
                            static_cast<int>(allTypes[ti].id));
                if (allTypes[ti].id == cur) selIdx = ti;
            }
            cb->setCurrentIndex(selIdx);
            auto* msbChk = new QCheckBox("MSB en haut (bit MSB = pin 0)", &dlg);
            msbChk->setChecked(n.packMsbFirst);
            lay->addRow("Type bus :", cb);
            lay->addRow(msbChk);
            auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel, &dlg);
            lay->addRow(btns);
            connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
            connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
            if (dlg.exec() == QDialog::Accepted) {
                PinType pt = static_cast<quint8>(cb->currentData().toInt());
                int bits   = PinTypeRegistry::instance().bitWidth(pt);
                pushUndoState();
                n.packMsbFirst = msbChk->isChecked();
                // remove all connections to this node (pin count may change)
                connections.erase(std::remove_if(connections.begin(), connections.end(),
                    [&](const Connection& c){ return c.fromNodeId==n.id||c.toNodeId==n.id; }),
                    connections.end());
                if (n.functionId == FN_PACK) {
                    n.numInputs  = bits;
                    n.numOutputs = 1;
                    n.inputPinTypes.fill(PinTypeId::Bit1, bits);
                    n.outputPinTypes.resize(1); n.outputPinTypes[0] = pt;
                } else {
                    n.numInputs  = 1;
                    n.numOutputs = bits;
                    n.inputPinTypes.resize(1); n.inputPinTypes[0] = pt;
                    n.outputPinTypes.fill(PinTypeId::Bit1, bits);
                }
                n.inputSignals.resize(n.numInputs, false);
                n.outputSignals.resize(n.numOutputs, false);
                n.inputBusValues.resize(n.numInputs, 0);
                n.outputBusValues.resize(n.numOutputs, 0);
                n.height = std::max(1, std::max(n.numInputs, n.numOutputs));
                if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
                rebuildLut(); propagateSignals(); update();
            }
        } else if (n.functionId==FN_CLOCK) {
            // Unified clock dialog with waveform preview
            QDialog dlg(this);
            dlg.setWindowTitle("⏱ Réglage CLOCK");
            auto* lay = new QVBoxLayout(&dlg);
            auto* form = new QFormLayout;
            auto* hiSpin = new QSpinBox(&dlg); hiSpin->setRange(1,999); hiSpin->setValue(n.clockHighTicks);
            auto* loSpin = new QSpinBox(&dlg); loSpin->setRange(1,999); loSpin->setValue(n.clockLowTicks);
            auto* enChk  = new QCheckBox("Pin EN (enable)", &dlg); enChk->setChecked(n.clockHasEnable);
            auto* invChk = new QCheckBox("Sortie Q̄ (phase inverse)", &dlg); invChk->setChecked(n.clockHasInvQ);
            form->addRow("Durée HIGH (ticks) :", hiSpin);
            form->addRow("Durée LOW (ticks) :",  loSpin);
            form->addRow(enChk);
            form->addRow(invChk);
            lay->addLayout(form);
            // Mini waveform preview widget
            class WavePreview : public QWidget {
            public:
                QSpinBox *hi, *lo;
                WavePreview(QSpinBox* h, QSpinBox* l, QWidget* p) : QWidget(p), hi(h), lo(l) {
                    setMinimumSize(240, 48);
                    setMaximumHeight(56);
                }
                void paintEvent(QPaintEvent*) override {
                    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
                    p.fillRect(rect(), QColor(0x12,0x12,0x1e));
                    int hiT = hi->value(), loT = lo->value();
                    int total = (hiT + loT) * 2;
                    if (total == 0) return;
                    float scaleX = float(width() - 8) / total;
                    float midY = height() / 2.0f, amp = height() * 0.35f;
                    p.setPen(QPen(QColor(0x00,0xbc,0xd4), 1.5));
                    float x = 4; bool state = true;
                    QPolygonF poly; poly << QPointF(x, midY + amp);
                    for (int rep = 0; rep < 2; ++rep) {
                        float dur = state ? hiT : loT;
                        float nextY = state ? (midY - amp) : (midY + amp);
                        poly << QPointF(x, nextY);
                        x += dur * scaleX;
                        poly << QPointF(x, nextY);
                        state = !state;
                        if (!state) { dur = loT; float nY = midY + amp; poly << QPointF(x, nY); x += dur * scaleX; poly << QPointF(x, nY); state = true; }
                    }
                    p.drawPolyline(poly);
                }
            };
            auto* wave = new WavePreview(hiSpin, loSpin, &dlg);
            connect(hiSpin, QOverload<int>::of(&QSpinBox::valueChanged), wave, QOverload<>::of(&QWidget::update));
            connect(loSpin, QOverload<int>::of(&QSpinBox::valueChanged), wave, QOverload<>::of(&QWidget::update));
            lay->addWidget(wave);
            auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel, &dlg);
            lay->addWidget(btns);
            connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
            connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
            if (dlg.exec() == QDialog::Accepted) {
                pushUndoState();
                bool hadEnable = n.clockHasEnable;
                (void)hadEnable;
                n.clockHighTicks = hiSpin->value();
                n.clockLowTicks  = loSpin->value();
                n.clockHasEnable = enChk->isChecked();
                n.clockHasInvQ   = invChk->isChecked();
                n.clockTickCount = 0;
                // Adjust pin counts
                n.numInputs  = n.clockHasEnable ? 1 : 0;
                n.numOutputs = n.clockHasInvQ   ? 2 : 1;
                n.inputPinTypes.resize(n.numInputs,  PinTypeId::Bit1);
                n.outputPinTypes.resize(n.numOutputs, PinTypeId::Bit1);
                n.inputSignals.resize(n.numInputs,   false);
                n.outputSignals.resize(n.numOutputs, false);
                n.height = std::max(1, std::max(n.numInputs, n.numOutputs));
                // Remove stale connections
                if (!hadEnable && n.clockHasEnable == false)
                    connections.erase(std::remove_if(connections.begin(), connections.end(),
                        [&](const Connection& c){ return c.toNodeId==n.id; }), connections.end());
                connections.erase(std::remove_if(connections.begin(), connections.end(),
                    [&](const Connection& c){
                        return (c.fromNodeId==n.id && c.fromOutputIndex >= n.numOutputs)
                            || (c.toNodeId==n.id   && c.toInputIndex   >= n.numInputs); }),
                    connections.end());
                if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
                rebuildLut(); propagateSignals(); update();
            }
        } else if (n.functionId==FN_DELAY) {
            QDialog dlg(this); dlg.setWindowTitle("⏱ Réglage DELAY");
            auto* lay     = new QVBoxLayout(&dlg);
            auto* form    = new QFormLayout;
            auto* tickSpin = new QSpinBox(&dlg); tickSpin->setRange(1,999); tickSpin->setValue(n.delayTicks);
            auto* stagesSpin = new QSpinBox(&dlg); stagesSpin->setRange(1,16); stagesSpin->setValue(n.numOutputs);
            form->addRow("Délai (ticks) :", tickSpin);
            form->addRow("Étages pipeline (sorties) :", stagesSpin);
            lay->addLayout(form);
            auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel, &dlg);
            lay->addWidget(btns);
            connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
            connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
            if (dlg.exec() == QDialog::Accepted) {
                pushUndoState();
                int stages = stagesSpin->value();
                n.delayTicks   = tickSpin->value();
                n.delayTickCount = 0;
                n.numOutputs   = stages;
                n.outputPinTypes.fill(PinTypeId::Bit1, stages);
                n.outputSignals.resize(stages, false);
                n.outputBusValues.resize(stages, 0);
                n.shiftReg.resize(stages, false);
                n.height = std::max(1, stages);
                connections.erase(std::remove_if(connections.begin(), connections.end(),
                    [&](const Connection& c){ return c.fromNodeId==n.id && c.fromOutputIndex>=stages; }),
                    connections.end());
                if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
                rebuildLut(); propagateSignals(); update();
            }
        } else if (n.functionId>=FN_USER_BASE) {
            if (FunctionRegistry::instance().findById(n.functionId))
                emit nodeDoubleClicked(n.name);
        }
    }
    if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
}

// ═══════════════════════════════════════════════════════════════
//  Wheel
// ═══════════════════════════════════════════════════════════════
void GridWidget::wheelEvent(QWheelEvent* e) {
    constexpr float step=1.15f, minZ=0.15f, maxZ=6.0f;
    QPointF cursor=e->position();
    QPointF before=toScene(cursor);
    zoomFactor*=(e->angleDelta().y()>0)?step:(1.0f/step);
    zoomFactor=std::clamp(zoomFactor,minZ,maxZ);
    QPointF after=toScene(cursor);
    viewOffset+=(after-before)*zoomFactor;
    if (currentFunction) { currentFunction->zoomFactor=zoomFactor; currentFunction->viewOffset=viewOffset; }
    update();
}

void GridWidget::resizeEvent(QResizeEvent* e) { QWidget::resizeEvent(e); }

// ═══════════════════════════════════════════════════════════════
//  Context Menu
// ═══════════════════════════════════════════════════════════════
void GridWidget::contextMenuEvent(QContextMenuEvent* e) {
    QPointF sp=toScene(e->pos());
    int idx=getNodeIndexAt(sp);
    QMenu menu(this);

    if (idx>=0) {
        Node& n=nodes[idx];
        menu.addAction(QString("🔷 %1").arg(n.name))->setEnabled(false);
        menu.addSeparator();

        // Toggle state
        if (n.functionId==FN_SWITCH) {
            auto* tog=menu.addAction(n.state ? "⬛ Mettre à 0" : "⬜ Mettre à 1");
            connect(tog,&QAction::triggered,this,[&]{ n.state=!n.state; propagateSignals(); update(); });
        }
        if (n.functionId==FN_INPUT) {
            auto* tog=menu.addAction(n.state ? "⬛ Mettre à 0" : "⬜ Mettre à 1");
            connect(tog,&QAction::triggered,this,[&]{ n.state=!n.state; propagateSignals(); update(); });
        }

        // CONSTANT: toggle or set bus value
        if (n.functionId==FN_CONSTANT) {
            bool busMode = !n.outputPinTypes.isEmpty() && n.outputPinTypes[0] != PinTypeId::Bit1;
            if (!busMode) {
                auto* tog=menu.addAction(n.state ? "⬛ Mettre à 0" : "⬜ Mettre à 1");
                connect(tog,&QAction::triggered,this,[&]{ n.state=!n.state; propagateSignals(); update(); });
            }
            // Bus mode toggle
            auto* busAct = menu.addAction(busMode ? "🔢 Passer en mode 1-bit" : "🔢 Passer en mode bus…");
            connect(busAct,&QAction::triggered,this,[this,&n,busMode]{
                pushUndoState();
                if (busMode) {
                    n.outputPinTypes.resize(1); n.outputPinTypes[0] = PinTypeId::Bit1;
                    n.counter = 0;
                    connections.erase(std::remove_if(connections.begin(),connections.end(),
                        [&](const Connection& c){ return c.fromNodeId==n.id; }),connections.end());
                } else {
                    QDialog dlg(this); dlg.setWindowTitle("CONSTANT bus");
                    auto* lay = new QFormLayout(&dlg);
                    auto* cb  = new QComboBox(&dlg);
                    const auto& allTypes = PinTypeRegistry::instance().all();
                    for (const auto& t : allTypes) {
                        if (t.bits <= 1) continue;
                        cb->addItem(QString("%1 (%2-bit)").arg(t.name).arg(t.bits), (int)t.id);
                    }
                    auto* valSpin = new QSpinBox(&dlg);
                    valSpin->setRange(0, 0xFFFF); valSpin->setValue(n.counter);
                    lay->addRow("Type :", cb);
                    lay->addRow("Valeur :", valSpin);
                    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dlg);
                    lay->addRow(btns);
                    connect(btns,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
                    connect(btns,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
                    if (dlg.exec()==QDialog::Accepted) {
                        PinType pt = static_cast<quint8>(cb->currentData().toInt());
                        n.outputPinTypes.resize(1); n.outputPinTypes[0] = pt;
                        n.counter = valSpin->value();
                        n.state   = (n.counter != 0);
                        connections.erase(std::remove_if(connections.begin(),connections.end(),
                            [&](const Connection& c){ return c.fromNodeId==n.id; }),connections.end());
                    }
                }
                if (currentFunction){currentFunction->nodes=nodes;currentFunction->connections=connections;}
                rebuildLut(); propagateSignals(); update();
            });
            if (busMode) {
                auto* setVal = menu.addAction("✏ Changer la valeur…");
                connect(setVal,&QAction::triggered,this,[this,&n]{
                    bool ok;
                    int v = QInputDialog::getInt(this,"CONSTANT – valeur","Valeur :",n.counter,0,0xFFFF,1,&ok);
                    if (!ok) return;
                    pushUndoState(); n.counter=v; n.state=(v!=0);
                    propagateSignals(); update();
                });
            }
        }

        // REROUTE: change type + fan-out
        if (n.functionId==FN_REROUTE) {
            auto* rerouteAct = menu.addAction("🔀 Type et sorties…");
            connect(rerouteAct,&QAction::triggered,this,[this,&n]{
                QDialog dlg(this);
                dlg.setWindowTitle("REROUTE – type et sorties");
                auto* lay  = new QFormLayout(&dlg);
                auto* cb   = new QComboBox(&dlg);
                PinType cur = n.inputType(0);
                int selIdx  = 0;
                const auto& allTypes = PinTypeRegistry::instance().all();
                for (int ti = 0; ti < allTypes.size(); ++ti) {
                    cb->addItem(QString("%1 (%2-bit)").arg(allTypes[ti].name).arg(allTypes[ti].bits),
                                static_cast<int>(allTypes[ti].id));
                    if (allTypes[ti].id == cur) selIdx = ti;
                }
                cb->setCurrentIndex(selIdx);
                auto* nOutSpin = new QSpinBox(&dlg);
                nOutSpin->setRange(1, 16); nOutSpin->setValue(n.numOutputs);
                nOutSpin->setToolTip("Nombre de sorties (fan-out)");
                lay->addRow("Type :", cb);
                lay->addRow("Sorties (fan-out) :", nOutSpin);
                auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel, &dlg);
                lay->addRow(btns);
                connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
                connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
                if (dlg.exec() == QDialog::Accepted) {
                    PinType pt = static_cast<quint8>(cb->currentData().toInt());
                    int nOut   = nOutSpin->value();
                    pushUndoState();
                    if (n.inputPinTypes.size()  < 1) n.inputPinTypes.resize(1,  PinTypeId::Bit1);
                    n.inputPinTypes[0]  = pt;
                    n.numOutputs = nOut;
                    n.outputPinTypes.fill(pt, nOut);
                    n.outputSignals.resize(nOut, false);
                    n.outputBusValues.resize(nOut, 0);
                    n.height = std::max(1, nOut);
                    // remove stale outbound connections
                    connections.erase(std::remove_if(connections.begin(), connections.end(),
                        [&](const Connection& c){ return c.fromNodeId==n.id && c.fromOutputIndex>=nOut; }),
                        connections.end());
                    for (Connection& c : connections)
                        if (c.toNodeId==n.id || c.fromNodeId==n.id) c.pinType = pt;
                    if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
                    rebuildLut(); propagateSignals(); update();
                }
            });
        }

        // AND / OR: variable input count
        if (n.functionId==FN_AND || n.functionId==FN_OR) {
            auto* addIn = menu.addAction("➕ Ajouter une entrée");
            connect(addIn,&QAction::triggered,this,[this,&n]{
                if (n.numInputs>=16) return;
                pushUndoState();
                n.numInputs++;
                n.height = n.numInputs;
                n.inputSignals.resize(n.numInputs, false);
                n.inputBusValues.resize(n.numInputs, 0);
                n.inputPinTypes.resize(n.numInputs, PinTypeId::Bit1);
                if (currentFunction) currentFunction->nodes=nodes;
                propagateSignals(); update();
            });
            if (n.numInputs>2) {
                auto* remIn = menu.addAction("➖ Retirer une entrée");
                connect(remIn,&QAction::triggered,this,[this,&n]{
                    pushUndoState();
                    int last = n.numInputs-1;
                    connections.erase(std::remove_if(connections.begin(),connections.end(),
                        [&](const Connection& c){ return c.toNodeId==n.id&&c.toInputIndex==last; }),
                        connections.end());
                    n.numInputs--;
                    n.height = n.numInputs;
                    n.inputSignals.resize(n.numInputs,false);
                    n.inputBusValues.resize(n.numInputs,0);
                    n.inputPinTypes.resize(n.numInputs,PinTypeId::Bit1);
                    if (currentFunction){currentFunction->nodes=nodes;currentFunction->connections=connections;}
                    propagateSignals(); update();
                });
            }
        }

        // LAMP: color and bus mode
        if (n.functionId==FN_LAMP) {
            bool busMode = !n.inputPinTypes.isEmpty() && n.inputPinTypes[0] != PinTypeId::Bit1;
            auto* busAct = menu.addAction(busMode ? "💡 Passer en mode 1-bit" : "🔢 Passer en mode bus…");
            connect(busAct,&QAction::triggered,this,[this,&n,busMode]{
                pushUndoState();
                if (busMode) {
                    n.numInputs=1; n.inputPinTypes.resize(1); n.inputPinTypes[0]=PinTypeId::Bit1;
                    connections.erase(std::remove_if(connections.begin(),connections.end(),
                        [&](const Connection& c){ return c.toNodeId==n.id; }),connections.end());
                } else {
                    QDialog dlg(this); dlg.setWindowTitle("LAMP bus");
                    auto* lay = new QFormLayout(&dlg);
                    auto* cb  = new QComboBox(&dlg);
                    const auto& allTypes = PinTypeRegistry::instance().all();
                    for (const auto& t : allTypes) { if (t.bits<=1) continue;
                        cb->addItem(QString("%1 (%2-bit)").arg(t.name).arg(t.bits),(int)t.id); }
                    lay->addRow("Type bus :", cb);
                    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dlg);
                    lay->addRow(btns);
                    connect(btns,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
                    connect(btns,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
                    if (dlg.exec()==QDialog::Accepted) {
                        PinType pt = static_cast<quint8>(cb->currentData().toInt());
                        n.numInputs=1; n.inputPinTypes.resize(1); n.inputPinTypes[0]=pt;
                        n.inputSignals.resize(1,false); n.inputBusValues.resize(1,0);
                        connections.erase(std::remove_if(connections.begin(),connections.end(),
                            [&](const Connection& c){ return c.toNodeId==n.id; }),connections.end());
                    }
                }
                if (currentFunction){currentFunction->nodes=nodes;currentFunction->connections=connections;}
                rebuildLut(); propagateSignals(); update();
            });
            auto* colOnAct = menu.addAction("🎨 Couleur ON…");
            connect(colOnAct,&QAction::triggered,this,[this,&n]{
                QColor c = QColorDialog::getColor(n.lampColorOn,this,"Couleur ON");
                if (c.isValid()) { pushUndoState(); n.lampColorOn=c; propagateSignals(); update(); }
            });
            auto* colOffAct = menu.addAction("🎨 Couleur OFF…");
            connect(colOffAct,&QAction::triggered,this,[this,&n]{
                QColor c = QColorDialog::getColor(n.lampColorOff,this,"Couleur OFF");
                if (c.isValid()) { pushUndoState(); n.lampColorOff=c; propagateSignals(); update(); }
            });
        }

        // SEG7: bus input mode, display mode, color
        if (n.functionId==FN_SEG7) {
            bool busMode = !n.inputPinTypes.isEmpty() && n.inputPinTypes[0] != PinTypeId::Bit1;
            auto* busAct = menu.addAction(busMode ? "🔢 Mode 4 entrées 1-bit" : "🔢 Mode entrée bus…");
            connect(busAct,&QAction::triggered,this,[this,&n,busMode]{
                pushUndoState();
                if (busMode) {
                    n.numInputs=4; n.inputPinTypes.fill(PinTypeId::Bit1,4);
                    n.inputSignals.resize(4,false); n.inputBusValues.resize(4,0);
                    connections.erase(std::remove_if(connections.begin(),connections.end(),
                        [&](const Connection& c){ return c.toNodeId==n.id; }),connections.end());
                } else {
                    QDialog dlg(this); dlg.setWindowTitle("SEG7 – mode bus");
                    auto* lay = new QFormLayout(&dlg);
                    auto* cb  = new QComboBox(&dlg);
                    const auto& allTypes = PinTypeRegistry::instance().all();
                    for (const auto& t : allTypes) { if (t.bits<=1) continue;
                        cb->addItem(QString("%1 (%2-bit)").arg(t.name).arg(t.bits),(int)t.id); }
                    lay->addRow("Type :", cb);
                    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dlg);
                    lay->addRow(btns);
                    connect(btns,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
                    connect(btns,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
                    if (dlg.exec()==QDialog::Accepted) {
                        PinType pt = static_cast<quint8>(cb->currentData().toInt());
                        n.numInputs=1; n.inputPinTypes.resize(1); n.inputPinTypes[0]=pt;
                        n.inputSignals.resize(1,false); n.inputBusValues.resize(1,0);
                        connections.erase(std::remove_if(connections.begin(),connections.end(),
                            [&](const Connection& c){ return c.toNodeId==n.id; }),connections.end());
                    }
                }
                if (currentFunction){currentFunction->nodes=nodes;currentFunction->connections=connections;}
                rebuildLut(); propagateSignals(); update();
            });
            auto* dispSub = menu.addMenu("📊 Mode d'affichage");
            auto* hexAct  = dispSub->addAction("Hexadécimal"); hexAct->setCheckable(true); hexAct->setChecked(n.seg7DisplayMode==0);
            auto* decAct  = dispSub->addAction("Décimal");     decAct->setCheckable(true); decAct->setChecked(n.seg7DisplayMode==1);
            connect(hexAct,&QAction::triggered,this,[this,&n]{ pushUndoState(); n.seg7DisplayMode=0; update(); });
            connect(decAct,&QAction::triggered,this,[this,&n]{ pushUndoState(); n.seg7DisplayMode=1; update(); });
            auto* segColAct = menu.addAction("🎨 Couleur des segments…");
            connect(segColAct,&QAction::triggered,this,[this,&n]{
                QColor c = QColorDialog::getColor(n.seg7SegColor,this,"Couleur segments");
                if (c.isValid()) { pushUndoState(); n.seg7SegColor=c; update(); }
            });
        }

        // PACK / UNPACK: type change
        if (n.functionId==FN_PACK||n.functionId==FN_UNPACK) {
            auto* t=menu.addAction("🔀 Changer le type bus…");
            connect(t,&QAction::triggered,this,[this,&n]{
                mouseDoubleClickEvent(nullptr);  // reuse double-click logic
            });
            // Actually re-implement inline to avoid nullptr deref:
            menu.actions().last()->disconnect();
            connect(menu.actions().last(),&QAction::triggered,this,[this,&n]{
                QDialog dlg(this);
                dlg.setWindowTitle(n.functionId==FN_PACK?"Type PACK":"Type UNPACK");
                auto* lay = new QFormLayout(&dlg);
                auto* cb  = new QComboBox(&dlg);
                PinType cur = (n.functionId==FN_PACK) ? n.outputType(0) : n.inputType(0);
                const auto& allTypes = PinTypeRegistry::instance().all();
                int selIdx=0;
                for (int ti=0;ti<allTypes.size();++ti) {
                    if (allTypes[ti].bits<=1) continue;
                    cb->addItem(QString("%1 (%2-bit)").arg(allTypes[ti].name).arg(allTypes[ti].bits),(int)allTypes[ti].id);
                    if (allTypes[ti].id==cur) selIdx=cb->count()-1;
                }
                cb->setCurrentIndex(selIdx);
                auto* msbChk = new QCheckBox("MSB en haut",&dlg); msbChk->setChecked(n.packMsbFirst);
                lay->addRow("Type bus :",cb); lay->addRow(msbChk);
                auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dlg);
                lay->addRow(btns);
                connect(btns,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
                connect(btns,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
                if (dlg.exec()==QDialog::Accepted) {
                    PinType pt = static_cast<quint8>(cb->currentData().toInt());
                    int bits = PinTypeRegistry::instance().bitWidth(pt);
                    pushUndoState(); n.packMsbFirst=msbChk->isChecked();
                    connections.erase(std::remove_if(connections.begin(),connections.end(),
                        [&](const Connection& c){ return c.fromNodeId==n.id||c.toNodeId==n.id; }),connections.end());
                    if (n.functionId==FN_PACK) {
                        n.numInputs=bits; n.numOutputs=1;
                        n.inputPinTypes.fill(PinTypeId::Bit1,bits);
                        n.outputPinTypes.resize(1); n.outputPinTypes[0]=pt;
                    } else {
                        n.numInputs=1; n.numOutputs=bits;
                        n.inputPinTypes.resize(1); n.inputPinTypes[0]=pt;
                        n.outputPinTypes.fill(PinTypeId::Bit1,bits);
                    }
                    n.inputSignals.resize(n.numInputs,false); n.outputSignals.resize(n.numOutputs,false);
                    n.inputBusValues.resize(n.numInputs,0);   n.outputBusValues.resize(n.numOutputs,0);
                    n.height=std::max(1,std::max(n.numInputs,n.numOutputs));
                    if (currentFunction){currentFunction->nodes=nodes;currentFunction->connections=connections;}
                    rebuildLut(); propagateSignals(); update();
                }
            });
            auto* msbAct = menu.addAction(n.packMsbFirst ? "🔃 MSB en bas (LSB=pin 0)" : "🔃 MSB en haut (MSB=pin 0)");
            connect(msbAct,&QAction::triggered,this,[this,&n]{
                pushUndoState(); n.packMsbFirst=!n.packMsbFirst; propagateSignals(); update();
            });
        }

        // REGISTER: options
        if (n.functionId==FN_REGISTER) {
            auto* regOpt = menu.addAction("⚙ Options du registre…");
            connect(regOpt,&QAction::triggered,this,[this,&n]{
                QDialog dlg(this); dlg.setWindowTitle("REGISTER – options");
                auto* lay = new QFormLayout(&dlg);
                auto* busWidthSpin = new QSpinBox(&dlg); busWidthSpin->setRange(1,32); busWidthSpin->setValue(n.registerBusWidth);
                busWidthSpin->setSpecialValueText("1 (mode 1-bit)");
                auto* rstChk   = new QCheckBox("Pin RST (reset)",&dlg); rstChk->setChecked(n.registerHasReset);
                auto* asyncChk = new QCheckBox("Reset asynchrone",&dlg); asyncChk->setChecked(n.registerResetAsync);
                auto* shiftChk = new QCheckBox("Mode shift register",&dlg); shiftChk->setChecked(n.registerShiftMode);
                auto* shiftOutSpin = new QSpinBox(&dlg); shiftOutSpin->setRange(1,32); shiftOutSpin->setValue(std::max(n.numOutputs,1));
                lay->addRow("Largeur bus (bits) :", busWidthSpin);
                lay->addRow(rstChk); lay->addRow(asyncChk);
                lay->addRow(shiftChk);
                lay->addRow("Sorties shift :", shiftOutSpin);
                auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dlg);
                lay->addRow(btns);
                connect(btns,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
                connect(btns,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
                if (dlg.exec()==QDialog::Accepted) {
                    pushUndoState();
                    n.registerBusWidth   = busWidthSpin->value();
                    n.registerHasReset   = rstChk->isChecked();
                    n.registerResetAsync = asyncChk->isChecked();
                    n.registerShiftMode  = shiftChk->isChecked();
                    int shiftOuts = shiftOutSpin->value();
                    // Recompute pin counts
                    // inputs: 0=CLK, 1=DATA, 2=RST (optional)
                    n.numInputs = 2 + (n.registerHasReset ? 1 : 0);
                    if (n.registerShiftMode) {
                        n.numOutputs = shiftOuts;
                        n.registerBusWidth = shiftOuts;
                    } else if (n.registerBusWidth > 1) {
                        n.numOutputs = 1;
                        // set bus pin types
                        n.inputPinTypes.resize(n.numInputs, PinTypeId::Bit1);
                        // find appropriate bus type for the width
                        PinType pt = PinTypeId::Bit8;
                        if (n.registerBusWidth > 8)  pt = PinTypeId::Bit16;
                        if (n.registerBusWidth > 16) pt = PinTypeId::Bit32;
                        n.inputPinTypes[1] = pt;  // DATA is bus
                        n.outputPinTypes.resize(1); n.outputPinTypes[0] = pt;
                        n.outputBusValues.resize(1,0);
                    } else {
                        n.numOutputs = 1;
                    }
                    n.inputPinTypes.resize(n.numInputs, PinTypeId::Bit1);
                    n.outputPinTypes.resize(n.numOutputs, PinTypeId::Bit1);
                    n.inputSignals.resize(n.numInputs, false);
                    n.outputSignals.resize(n.numOutputs, false);
                    n.inputBusValues.resize(n.numInputs, 0);
                    n.outputBusValues.resize(n.numOutputs, 0);
                    n.height = std::max(1, std::max(n.numInputs, n.numOutputs));
                    if (n.registerShiftMode) n.shiftReg.resize(shiftOuts, false);
                    connections.erase(std::remove_if(connections.begin(),connections.end(),
                        [&](const Connection& c){
                            return (c.toNodeId==n.id&&c.toInputIndex>=n.numInputs)
                                || (c.fromNodeId==n.id&&c.fromOutputIndex>=n.numOutputs); }),
                        connections.end());
                    if (currentFunction){currentFunction->nodes=nodes;currentFunction->connections=connections;}
                    rebuildLut(); propagateSignals(); update();
                }
            });
        }

        // INPUT / OUTPUT rename
        if (n.functionId==FN_INPUT||n.functionId==FN_OUTPUT) {
            auto* ren = menu.addAction("✏ Renommer…");
            connect(ren,&QAction::triggered,this,[this,&n]{
                bool ok;
                QString newName = QInputDialog::getText(this,"Renommer","Nom du pin :",QLineEdit::Normal,n.name,&ok);
                if (ok&&!newName.trimmed().isEmpty()) {
                    pushUndoState(); n.name=newName.trimmed();
                    if (currentFunction) { currentFunction->nodes=nodes; }
                    update();
                }
            });
        }

        if (n.functionId!=FN_INPUT&&n.functionId!=FN_OUTPUT) {
            menu.addSeparator();
            auto* del=menu.addAction("🗑 Supprimer");
            connect(del,&QAction::triggered,this,[&]{
                for (Node& nd : nodes) nd.isSelected=(nd.id==n.id);
                removeSelectedNodes();
            });
        }
        if (n.functionId>=FN_USER_BASE) {
            auto* op=menu.addAction("📂 Ouvrir");
            connect(op,&QAction::triggered,this,[&]{ emit nodeDoubleClicked(n.name); });
        }
    } else {
        auto* qp=menu.addAction("⚡ Placer un composant…"); qp->setShortcut(Qt::Key_Tab);
        connect(qp,&QAction::triggered,this,[this,e]{
            m_quickPlace->showAt(toScene(e->pos()),e->pos(),false,-1,0);
        });
        menu.addSeparator();
        auto* sa=menu.addAction("☑ Tout sélectionner");
        connect(sa,&QAction::triggered,this,[&]{ for (Node& n : nodes) n.isSelected=true; update(); });
        auto* fit=menu.addAction("⊡ Ajuster la vue");
        connect(fit,&QAction::triggered,this,[&]{ fitToContent(); });
        auto* rst=menu.addAction("🏠 Réinitialiser la vue");
        connect(rst,&QAction::triggered,this,[&]{ resetView(); });
        menu.addSeparator();
        if (!clipboard.isEmpty()) {
            auto* paste=menu.addAction("📋 Coller");
            connect(paste,&QAction::triggered,this,&GridWidget::pasteNodes);
        }
    }
    if (!nodes.isEmpty()) {
        auto* cp=menu.addAction("📋 Copier la sélection");
        connect(cp,&QAction::triggered,this,&GridWidget::copySelectedNodes);
    }
    menu.exec(e->globalPos());
}