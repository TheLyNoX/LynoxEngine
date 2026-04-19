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
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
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
            n.height=std::max(upd.numInputs,upd.numOutputs); n.width=2;
        }
    }
    connections.erase(std::remove_if(connections.begin(), connections.end(),
        [&](const Connection& c){
            const Node* f=getNodeById(c.fromNodeId);
            const Node* t=getNodeById(c.toNodeId);
            return !f||!t||c.fromOutputIndex>=f->numOutputs||c.toInputIndex>=t->numInputs;
        }), connections.end());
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
                c.toNodeId=node.id; c.toInputIndex=freeIn; connections.append(c);
                emit statusMessage(tr("Connexion créée automatiquement"));
            }
        } else if (fromInput && node.numOutputs>0) {
            connections.erase(std::remove_if(connections.begin(),connections.end(),
                [&](const Connection& c){ return c.toNodeId==fromNodeId&&c.toInputIndex==fromInputIndex; }),
                connections.end());
            Connection c; c.fromNodeId=node.id; c.fromOutputIndex=0;
            c.toNodeId=fromNodeId; c.toInputIndex=fromInputIndex; connections.append(c);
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
        if (n.functionId==FN_CONSTANT||n.functionId==FN_INPUT||n.functionId==FN_SWITCH) {
            n.state=!n.state; propagateSignals(); update();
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
            lay->addRow("Type :", cb);
            auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel, &dlg);
            lay->addRow(btns);
            connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
            connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
            if (dlg.exec() == QDialog::Accepted) {
                PinType pt = static_cast<quint8>(cb->currentData().toInt());
                pushUndoState();
                if (n.inputPinTypes.size()  < 1) n.inputPinTypes.resize(1,  PinTypeId::Bit1);
                if (n.outputPinTypes.size() < 1) n.outputPinTypes.resize(1, PinTypeId::Bit1);
                n.inputPinTypes[0]  = pt;
                n.outputPinTypes[0] = pt;
                for (Connection& c : connections) {
                    if (c.toNodeId == n.id || c.fromNodeId == n.id)
                        c.pinType = pt;
                }
                if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
                propagateSignals(); update();
            }
        } else if (n.functionId==FN_CLOCK) {
            bool ok;
            int hi=QInputDialog::getInt(this,"CLOCK – ticks HIGH","Durée HIGH :",n.clockHighTicks,1,999,1,&ok);
            if (!ok) return;
            int lo=QInputDialog::getInt(this,"CLOCK – ticks LOW","Durée LOW :",n.clockLowTicks,1,999,1,&ok);
            if (!ok) return;
            pushUndoState(); n.clockHighTicks=hi; n.clockLowTicks=lo; n.clockTickCount=0; update();
        } else if (n.functionId==FN_DELAY) {
            bool ok;
            int d=QInputDialog::getInt(this,"DELAY – durée","Durée (ticks) :",n.delayTicks,1,999,1,&ok);
            if (!ok) return;
            pushUndoState(); n.delayTicks=d; n.delayTickCount=0; update();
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
        if (n.functionId==FN_CONSTANT||n.functionId==FN_INPUT||n.functionId==FN_SWITCH) {
            auto* tog=menu.addAction(n.state ? "⬛ Mettre à 0" : "⬜ Mettre à 1");
            connect(tog,&QAction::triggered,this,[&]{ n.state=!n.state; propagateSignals(); update(); });
        }
        if (n.functionId==FN_REROUTE) {
            auto* t=menu.addAction("🔀 Changer le type…");
            connect(t,&QAction::triggered,this,[this,&n]{
                QDialog dlg(this); dlg.setWindowTitle("Type du Reroute");
                auto* lay = new QFormLayout(&dlg);
                auto* cb  = new QComboBox(&dlg);
                PinType cur = n.inputType(0);
                int selIdx = 0;
                const auto& allTypes = PinTypeRegistry::instance().all();
                for (int ti = 0; ti < allTypes.size(); ++ti) {
                    cb->addItem(QString("%1 (%2-bit)").arg(allTypes[ti].name).arg(allTypes[ti].bits),
                                static_cast<int>(allTypes[ti].id));
                    if (allTypes[ti].id == cur) selIdx = ti;
                }
                cb->setCurrentIndex(selIdx);
                lay->addRow("Type :", cb);
                auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dlg);
                lay->addRow(btns);
                connect(btns,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
                connect(btns,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
                if (dlg.exec()==QDialog::Accepted) {
                    PinType pt = static_cast<quint8>(cb->currentData().toInt());
                    pushUndoState();
                    if (n.inputPinTypes.size()  < 1) n.inputPinTypes.resize(1,  PinTypeId::Bit1);
                    if (n.outputPinTypes.size() < 1) n.outputPinTypes.resize(1, PinTypeId::Bit1);
                    n.inputPinTypes[0]  = pt;
                    n.outputPinTypes[0] = pt;
                    for (Connection& c : connections)
                        if (c.toNodeId==n.id||c.fromNodeId==n.id) c.pinType=pt;
                    if (currentFunction) { currentFunction->nodes=nodes; currentFunction->connections=connections; }
                    propagateSignals(); update();
                }
            });
        }
        if (n.functionId==FN_CLOCK) {
            auto* t=menu.addAction("⏱ Régler la durée…");
            connect(t,&QAction::triggered,this,[this,&n]{
                bool ok;
                int hi=QInputDialog::getInt(this,"CLOCK – HIGH","Durée HIGH :",n.clockHighTicks,1,999,1,&ok);
                if (!ok) return;
                int lo=QInputDialog::getInt(this,"CLOCK – LOW","Durée LOW :",n.clockLowTicks,1,999,1,&ok);
                if (!ok) return;
                pushUndoState(); n.clockHighTicks=hi; n.clockLowTicks=lo; n.clockTickCount=0; update();
            });
        }
        if (n.functionId==FN_DELAY) {
            auto* t=menu.addAction("⏱ Régler le délai…");
            connect(t,&QAction::triggered,this,[this,&n]{
                bool ok;
                int d=QInputDialog::getInt(this,"DELAY","Durée (ticks):",n.delayTicks,1,999,1,&ok);
                if (!ok) return;
                pushUndoState(); n.delayTicks=d; n.delayTickCount=0; update();
            });
        }
        if (n.functionId!=FN_INPUT&&n.functionId!=FN_OUTPUT) {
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