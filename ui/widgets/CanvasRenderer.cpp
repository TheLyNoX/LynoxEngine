#include "CanvasRenderer.h"
#include "../../Theme.h"
#include "../../core/PinType.h"
#include <QPainterPath>
#include <QLinearGradient>
#include <algorithm>
#include <cmath>

// ─────────────────────────────────────────────
//  Coordinate helpers
// ─────────────────────────────────────────────
QPointF CanvasRenderer::toScene(const QPointF& vp, const QPointF& vo, float z) {
    return (vp - vo) / z;
}
QPointF CanvasRenderer::toView(const QPointF& sp, const QPointF& vo, float z) {
    return sp * z + vo;
}
QPointF CanvasRenderer::outputPinPos(const Node& n, int idx) {
    return { qreal((n.x + n.width) * GRID_SIZE),
             qreal(n.y * GRID_SIZE + idx * GRID_SIZE + GRID_SIZE / 2.0) };
}
QPointF CanvasRenderer::inputPinPos(const Node& n, int idx) {
    return { qreal(n.x * GRID_SIZE),
             qreal(n.y * GRID_SIZE + idx * GRID_SIZE + GRID_SIZE / 2.0) };
}

// ─────────────────────────────────────────────
//  Full render
// ─────────────────────────────────────────────
void CanvasRenderer::render(QPainter& p,
                             const QRect& viewport,
                             const QVector<Node>& nodes,
                             const QVector<Connection>& connections,
                             const QPointF& viewOffset,
                             float zoom,
                             const CanvasRenderState& state)
{
    // Antialiasing conditionnel selon le zoom (perf avec beaucoup de nodes)
    p.setRenderHint(QPainter::Antialiasing,     zoom > 0.3f);
    p.setRenderHint(QPainter::TextAntialiasing, zoom > 0.35f);
    p.fillRect(viewport, QColor(Theme::BG));

    // Région scène visible (avec marge) pour le culling
    const float margin = float(GRID_SIZE) * 3.f;
    QRectF visibleScene(
        (-viewOffset.x()) / zoom - margin,
        (-viewOffset.y()) / zoom - margin,
        viewport.width()  / zoom + margin * 2.f,
        viewport.height() / zoom + margin * 2.f);

    p.save();
    p.translate(viewOffset);
    p.scale(zoom, zoom);

    drawGrid(p, viewport, viewOffset, zoom);
    drawOrigin(p);
    drawConnections(p, nodes, connections, zoom, visibleScene);
    drawTempConn(p, state, zoom);
    for (const Node& n : nodes) {
        // Culling : ne dessiner que les nodes visibles
        QRectF nr(n.x * GRID_SIZE, n.y * GRID_SIZE,
                  n.width * GRID_SIZE, n.height * GRID_SIZE);
        if (!visibleScene.intersects(nr)) continue;
        drawNode(p, n, state, zoom);
    }
    drawSelectionRect(p, state, zoom);

    p.restore();
}

// ─────────────────────────────────────────────
//  Grid
// ─────────────────────────────────────────────
void CanvasRenderer::drawGrid(QPainter& p, const QRect& vp,
                               const QPointF& vo, float zoom)
{
    // Calculer la région scène visible directement depuis viewOffset et zoom
    // (évite les sauts dus à l'inversion de transform flottante lors du pan)
    float left   = float(-vo.x()) / zoom;
    float top    = float(-vo.y()) / zoom;
    float right  = float(vp.width()  - vo.x()) / zoom;
    float bottom = float(vp.height() - vo.y()) / zoom;

    int sx = int(std::floor(left   / GRID_SIZE)) * GRID_SIZE;
    int ex = int(std::ceil (right  / GRID_SIZE)) * GRID_SIZE;
    int sy = int(std::floor(top    / GRID_SIZE)) * GRID_SIZE;
    int ey = int(std::ceil (bottom / GRID_SIZE)) * GRID_SIZE;

    p.setPen(QPen(QColor(Theme::GRID_MINOR), 0.5 / zoom));
    for (int x = sx; x <= ex; x += GRID_SIZE) p.drawLine(x, sy, x, ey);
    for (int y = sy; y <= ey; y += GRID_SIZE) p.drawLine(sx, y, ex, y);

    p.setPen(QPen(QColor(Theme::GRID_MAJOR), 1.0 / zoom));
    for (int x = sx; x <= ex; x += GRID_SIZE * 5) p.drawLine(x, sy, x, ey);
    for (int y = sy; y <= ey; y += GRID_SIZE * 5) p.drawLine(sx, y, ex, y);
}

void CanvasRenderer::drawOrigin(QPainter& p) {
    // zoom already applied via p.transform()
    float zoom = float(p.transform().m11());
    QPen pen(QColor(Theme::GRID_ORIGIN), 1.5 / zoom);
    pen.setStyle(Qt::DashLine);
    p.setPen(pen);
    p.drawLine(-GRID_SIZE, 0, GRID_SIZE, 0);
    p.drawLine(0, -GRID_SIZE, 0, GRID_SIZE);
}

// ─────────────────────────────────────────────
//  Connections
// ─────────────────────────────────────────────
static const Node* nodeById(const QVector<Node>& nodes, int id) {
    for (const Node& n : nodes) if (n.id == id) return &n;
    return nullptr;
}

void CanvasRenderer::drawConnections(QPainter& p,
                                      const QVector<Node>& nodes,
                                      const QVector<Connection>& conns,
                                      float zoom,
                                      const QRectF& visibleScene)
{
    for (const Connection& c : conns) {
        const Node* from = nodeById(nodes, c.fromNodeId);
        const Node* to   = nodeById(nodes, c.toNodeId);
        if (!from || !to) continue;

        QPointF start = outputPinPos(*from, c.fromOutputIndex);
        QPointF end   = inputPinPos (*to,   c.toInputIndex);

        // Culling : skip les connexions dont les deux extrémités sont hors vue
        // (on garde une marge car la courbe de Bézier peut sortir de la bbox)
        QRectF connBounds = QRectF(start, end).normalized()
                                .adjusted(-80, -80, 80, 80);
        if (!visibleScene.intersects(connBounds)) continue;

        float dx = std::abs(end.x() - start.x()) * 0.5f;

        QPainterPath path;
        path.moveTo(start);
        path.cubicTo(start + QPointF(dx,0), end - QPointF(dx,0), end);

        // Couleur selon le type de pin
        QColor wireCol = pinTypeColor(c.pinType, c.active);
        float  wireW   = c.active ? 2.5f : 1.5f;
        // Bus > 1 bit : ligne plus épaisse
        if (c.pinType != PinTypeId::Bit1) wireW += 0.5f;

        p.setPen(QPen(wireCol, wireW / zoom, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);

        // Glow uniquement si actif ET zoom suffisant (perf)
        if (c.active && zoom > 0.35f) {
            QColor glowCol = wireCol;
            glowCol.setAlpha(35);
            QPen glow(glowCol, 6.0f / zoom, Qt::SolidLine, Qt::RoundCap);
            p.setPen(glow); p.drawPath(path);
        }

        // Afficher la valeur du bus pour les connexions multi-bits
        if (c.pinType != PinTypeId::Bit1 && zoom > 0.45f) {
            // Point milieu de la courbe de Bézier (t=0.5)
            float t = 0.5f, mt = 0.5f;
            QPointF p1 = start + QPointF(dx, 0);
            QPointF p2 = end   - QPointF(dx, 0);
            QPointF mid = mt*mt*mt*start + 3*mt*mt*t*p1 + 3*mt*t*t*p2 + t*t*t*end;

            int bits = pinBitWidth(c.pinType);
            quint32 mask = (bits >= 32) ? 0xFFFFFFFFu : ((1u << bits) - 1u);
            quint32 val  = c.busValue & mask;

            QString label;
            if      (bits <= 8)  label = QString("0x%1").arg(val, 2, 16, QChar('0')).toUpper();
            else if (bits <= 16) label = QString("0x%1").arg(val, 4, 16, QChar('0')).toUpper();
            else                 label = QString("0x%1").arg(val, 8, 16, QChar('0')).toUpper();

            QFont f = p.font();
            f.setPointSizeF(std::max(4.5, 7.0 / zoom));
            f.setBold(false);
            p.setFont(f);

            // Fond semi-transparent pour lisibilité
            QFontMetricsF fm(f);
            QRectF lblRect = fm.boundingRect(label);
            lblRect.moveCenter(mid - QPointF(0, 8.0 / zoom));
            lblRect = lblRect.adjusted(-3, -1, 3, 1);

            p.setPen(Qt::NoPen);
            QColor bg(0x0a, 0x0a, 0x14, 180);
            p.setBrush(bg);
            p.drawRoundedRect(lblRect, 2, 2);

            p.setPen(wireCol.lighter(130));
            p.setBrush(Qt::NoBrush);
            p.drawText(lblRect, Qt::AlignCenter, label);
        }
    }
}

// ─────────────────────────────────────────────
//  Temp connection
// ─────────────────────────────────────────────
void CanvasRenderer::drawTempConn(QPainter& p, const CanvasRenderState& s, float zoom) {
    if (!s.isConnecting && !s.isReconnecting) return;
    QPointF end = s.snapActive ? s.snapPinPos : s.currentMouseScenePos;
    float dx = std::abs(end.x() - s.connectionStartPos.x()) * 0.5f;

    QPainterPath path;
    path.moveTo(s.connectionStartPos);
    path.cubicTo(s.connectionStartPos + QPointF(dx,0), end - QPointF(dx,0), end);

    QColor col = s.snapActive ? QColor(Theme::PIN_SNAP) : QColor(Theme::WIRE_TEMP);
    p.setPen(QPen(col, 2.0f / zoom, Qt::DashLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);

    if (s.snapActive) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(Theme::PIN_SNAP));
        p.drawEllipse(end, double(PIN_RADIUS * 1.5), double(PIN_RADIUS * 1.5));
    }
}

// ─────────────────────────────────────────────
//  Selection rect
// ─────────────────────────────────────────────
void CanvasRenderer::drawSelectionRect(QPainter& p, const CanvasRenderState& s, float zoom) {
    if (!s.isSelecting) return;
    QRectF r = QRectF(s.selectionStart, s.selectionEnd).normalized();
    p.setPen(QPen(QColor(Theme::SEL_BORDER), 1.5 / zoom, Qt::DashLine));
    p.setBrush(QColor(Theme::SEL_FILL));
    p.drawRoundedRect(r, 3, 3);
}

// ─────────────────────────────────────────────
//  Node label
// ─────────────────────────────────────────────
void CanvasRenderer::drawNodeLabel(QPainter& p, const Node& node,
                                    const QRect& rect, float zoom)
{
    bool topLabel = (node.numInputs > 2 || node.numOutputs > 2);
    if (topLabel) {
        QRect lr(rect.left(), rect.top() - 18, rect.width(), 16);
        p.setPen(QColor(Theme::TEXT_MUTED));
        QFont f = p.font();
        f.setPointSizeF(std::max(6.0, 8.0 / zoom)); f.setBold(false); p.setFont(f);
        p.drawText(lr, Qt::AlignCenter, node.name);
    } else {
        p.setPen(QColor(Theme::NODE_TEXT));
        QFont f = p.font();
        f.setPointSizeF(std::max(7.0, 9.0 / zoom)); f.setBold(true); p.setFont(f);
        p.drawText(rect, Qt::AlignCenter, node.name);
    }
}

// ─────────────────────────────────────────────
//  SEG7 display
// ─────────────────────────────────────────────
void CanvasRenderer::drawSeg7(QPainter& p, const Node& node, const QRect& rect) {
    static const bool segMap[16][7] = {
        {1,1,1,1,1,1,0},{0,1,1,0,0,0,0},{1,1,0,1,1,0,1},{1,1,1,1,0,0,1},
        {0,1,1,0,0,1,1},{1,0,1,1,0,1,1},{1,0,1,1,1,1,1},{1,1,1,0,0,0,0},
        {1,1,1,1,1,1,1},{1,1,1,1,0,1,1},{1,1,1,0,1,1,1},{0,0,1,1,1,1,1},
        {1,0,0,1,1,1,0},{0,1,1,1,1,0,1},{1,0,0,1,1,1,1},{1,0,0,0,1,1,1}
    };

    // Determine display value
    int value = 0;
    bool busMode = !node.inputPinTypes.isEmpty() && node.inputPinTypes[0] != PinTypeId::Bit1;
    if (busMode) {
        quint32 raw = node.inputBusValues.isEmpty() ? 0 : node.inputBusValues[0];
        // Display mode: 0=hex, 1=decimal, 2=binary
        if (node.seg7DisplayMode == 1) {
            // decimal mod 10 on the single digit
            value = int(raw % 10);
        } else if (node.seg7DisplayMode == 2) {
            // binary: just show bit0
            value = int(raw & 0xF);
        } else {
            value = int(raw & 0xF);
        }
    } else {
        for (int i = 0; i < std::min(4, node.numInputs); ++i)
            if (i < node.inputSignals.size() && node.inputSignals[i]) value |= (1 << i);
    }
    value = std::clamp(value, 0, 15);

    float m  = rect.width() * 0.12f;
    float x0 = rect.left() + m, y0 = rect.top() + m;
    float w  = rect.width() - 2*m, h = rect.height() - 2*m;
    float t  = w * 0.12f, hh = h / 2.0f;
    struct Seg { float x,y,W,H; };
    Seg segs[7] = {
        {x0+t,y0,w-2*t,t},{x0+w-t,y0+t,t,hh-2*t},{x0+w-t,y0+hh+t,t,hh-2*t},
        {x0+t,y0+h-t,w-2*t,t},{x0,y0+hh+t,t,hh-2*t},{x0,y0+t,t,hh-2*t},
        {x0+t,y0+hh-t/2,w-2*t,t}
    };
    QColor segOn  = node.seg7SegColor.isValid() ? node.seg7SegColor : QColor(0xff,0x22,0x22);
    QColor segOff = QColor(
        std::max(0, segOn.red()   / 8),
        std::max(0, segOn.green() / 8),
        std::max(0, segOn.blue()  / 8)
    );
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 7; ++i) {
        p.setBrush(segMap[value][i] ? segOn : segOff);
        p.drawRect(QRectF(segs[i].x, segs[i].y, segs[i].W, segs[i].H));
    }
}

// ─────────────────────────────────────────────
//  Input / Output pins
// ─────────────────────────────────────────────
void CanvasRenderer::drawInputPins(QPainter& p, const Node& n,
                                    const CanvasRenderState& s, float zoom)
{
    for (int i = 0; i < n.numInputs; ++i) {
        QPointF pp  = inputPinPos(n, i);
        bool active  = i < n.inputSignals.size() && n.inputSignals[i];
        bool hovered = s.hoveredNodeId == n.id && !s.hoveredPinOutput && s.hoveredPinIndex == i;
        bool isSnap  = s.snapActive && s.snapToNodeId == n.id && !s.snapToIsOutput && s.snapToPinIndex == i;

        PinType pt = n.inputType(i);
        QColor col = pinTypeColor(pt, active);
        if (hovered) col = QColor(Theme::PIN_HOVER);
        if (isSnap)  col = QColor(Theme::PIN_SNAP);

        p.setPen(QPen(col, 1.5 / zoom));
        p.drawLine(pp + QPointF(-PIN_RADIUS, 0), pp);

        if (isSnap) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x00, 0xff, 0xcc, 40));
            p.drawEllipse(pp, double(PIN_RADIUS*2.5), double(PIN_RADIUS*2.5));
        }
        p.setPen(QPen(col.darker(120), 1.0 / zoom));
        p.setBrush(col);
        p.drawEllipse(pp, double(PIN_RADIUS), double(PIN_RADIUS));

        // Label de type si pin multi-bits et zoom suffisant
        if (pt != PinTypeId::Bit1 && zoom > 0.5f) {
            QFont f = p.font(); f.setPointSizeF(std::max(4.0, 5.5 / zoom)); p.setFont(f);
            p.setPen(col.lighter(130));
            p.drawText(QRectF(pp.x() + 4, pp.y() - 8, 38, 14),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       pinTypeName(pt));
        }
    }
}

void CanvasRenderer::drawOutputPins(QPainter& p, const Node& n,
                                     const CanvasRenderState& s, float zoom)
{
    for (int i = 0; i < n.numOutputs; ++i) {
        QPointF pp  = outputPinPos(n, i);
        bool active  = i < n.outputSignals.size() && n.outputSignals[i];
        bool hovered = s.hoveredNodeId == n.id && s.hoveredPinOutput && s.hoveredPinIndex == i;
        bool isSnap  = s.snapActive && s.snapToNodeId == n.id && s.snapToIsOutput && s.snapToPinIndex == i;

        PinType pt = n.outputType(i);
        QColor col = pinTypeColor(pt, active);
        if (hovered) col = QColor(Theme::PIN_HOVER);
        if (isSnap)  col = QColor(Theme::PIN_SNAP);

        p.setPen(QPen(col, 1.5 / zoom));
        p.drawLine(pp, pp + QPointF(PIN_RADIUS, 0));

        if (isSnap) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x00, 0xff, 0xcc, 40));
            p.drawEllipse(pp, double(PIN_RADIUS*2.5), double(PIN_RADIUS*2.5));
        }
        p.setPen(QPen(col.darker(120), 1.0 / zoom));
        p.setBrush(col);
        p.drawEllipse(pp, double(PIN_RADIUS), double(PIN_RADIUS));

        // Label de type si pin multi-bits et zoom suffisant
        if (pt != PinTypeId::Bit1 && zoom > 0.5f) {
            QFont f = p.font(); f.setPointSizeF(std::max(4.0, 5.5 / zoom)); p.setFont(f);
            p.setPen(col.lighter(130));
            p.drawText(QRectF(pp.x() - 40, pp.y() - 8, 36, 14),
                       Qt::AlignRight | Qt::AlignVCenter,
                       pinTypeName(pt));
        }
    }
}

// ─────────────────────────────────────────────
//  Full node draw
// ─────────────────────────────────────────────
void CanvasRenderer::drawNode(QPainter& p, const Node& node,
                               const CanvasRenderState& s, float zoom)
{
    QRect rect(node.x * GRID_SIZE, node.y * GRID_SIZE,
               node.width * GRID_SIZE, node.height * GRID_SIZE);

    if (zoom > 0.5f) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0,0,0,80));
        p.drawRoundedRect(rect.adjusted(3,3,4,4), 6, 6);
    }

    QLinearGradient grad(rect.topLeft(), rect.bottomLeft());
    grad.setColorAt(0, node.color.lighter(130));
    grad.setColorAt(1, node.color);
    p.setBrush(grad);

    QColor borderCol = node.isSelected ? QColor(Theme::NODE_SELECTED) : QColor(Theme::NODE_BORDER);
    float borderW = node.isSelected ? 2.5f : 1.5f;
    p.setPen(QPen(borderCol, borderW / zoom));
    p.drawRoundedRect(rect, 5, 5);

    bool hasSpecial = (node.functionId == FN_LAMP     || node.functionId == FN_CONSTANT ||
                       node.functionId == FN_SEG7     || node.functionId == FN_CLOCK    ||
                       node.functionId == FN_REROUTE  || node.functionId == FN_SWITCH   ||
                       node.functionId == FN_REGISTER);

    if (!hasSpecial) drawNodeLabel(p, node, rect, zoom);

    // ── Special visuals ──

    // LAMP
    if (node.functionId == FN_LAMP) {
        QColor onCol  = node.lampColorOn;
        QColor offCol = node.lampColorOff;
        if (node.state) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(onCol.red(), onCol.green(), onCol.blue(), 40));
            p.drawRoundedRect(rect.adjusted(-4,-4,4,4), 8, 8);
        }
        // Bus mode: show hex value
        bool busMode = !node.inputPinTypes.isEmpty() && node.inputPinTypes[0] != PinTypeId::Bit1;
        if (busMode) {
            p.setPen(node.state ? onCol : offCol);
            QFont sf = p.font(); sf.setPointSizeF(8.0/zoom); sf.setBold(true); p.setFont(sf);
            quint32 val = quint32(node.counter);
            int bits = pinBitWidth(node.inputPinTypes[0]);
            QString label = bits <= 8
                ? QString("0x%1").arg(val & 0xFF, 2, 16, QChar('0')).toUpper()
                : QString("0x%1").arg(val & 0xFFFF, 4, 16, QChar('0')).toUpper();
            p.drawText(rect, Qt::AlignCenter, label);
        } else {
            p.setPen(node.state ? onCol : QColor(0x66,0x66,0x88));
            QFont sf = p.font(); sf.setPointSizeF(11.0/zoom); sf.setBold(false); p.setFont(sf);
            p.drawText(rect, Qt::AlignCenter, node.state ? "💡" : "○");
        }
    }

    // CONSTANT
    if (node.functionId == FN_CONSTANT) {
        bool busMode = !node.outputPinTypes.isEmpty() && node.outputPinTypes[0] != PinTypeId::Bit1;
        if (node.state || busMode) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0xff,0xd7,0x00,40));
            p.drawRoundedRect(rect.adjusted(-4,-4,4,4), 8, 8);
        }
        if (busMode) {
            p.setPen(QColor(0xff,0xd7,0x00));
            QFont sf = p.font(); sf.setPointSizeF(8.0/zoom); sf.setBold(true); p.setFont(sf);
            int bits = pinBitWidth(node.outputPinTypes[0]);
            quint32 val = quint32(node.counter);
            QString label = bits <= 8
                ? QString("0x%1").arg(val & 0xFF, 2, 16, QChar('0')).toUpper()
                : QString("0x%1").arg(val & 0xFFFF, 4, 16, QChar('0')).toUpper();
            p.drawText(rect, Qt::AlignCenter, label);
        } else {
            p.setPen(node.state ? QColor(0xff,0xd7,0x00) : QColor(0x66,0x66,0x88));
            QFont sf = p.font(); sf.setPointSizeF(11.0/zoom); sf.setBold(false); p.setFont(sf);
            p.drawText(rect, Qt::AlignCenter, node.state ? "1" : "0");
        }
    }

    if (node.functionId == FN_SEG7) drawSeg7(p, node, rect);

    // CLOCK
    if (node.functionId == FN_CLOCK) {
        QFont sf = p.font(); sf.setPointSizeF(7.5/zoom); p.setFont(sf);
        p.setPen(node.state ? QColor(0x00,0xbc,0xd4) : QColor(0x55,0x55,0x88));
        QString info = QString("CLK\n▶%1 ▌%2").arg(node.clockHighTicks).arg(node.clockLowTicks);
        if (node.clockHasEnable) info += "\n[EN]";
        p.drawText(rect, Qt::AlignCenter, info);
    }

    if (node.functionId == FN_SWITCH) {
        p.setPen(node.state ? QColor(0x00,0xe6,0x76) : QColor(0x55,0x55,0x77));
        QFont sf = p.font(); sf.setPointSizeF(9.0/zoom); sf.setBold(true); p.setFont(sf);
        p.drawText(rect, Qt::AlignCenter, node.state ? "ON" : "OFF");
        QRect sliderBg = rect.adjusted(6, rect.height()*2/3, -6, -4);
        p.setBrush(QColor(0x22,0x22,0x3a)); p.setPen(Qt::NoPen);
        p.drawRoundedRect(sliderBg, 4, 4);
        QRect thumb = node.state
            ? QRect(sliderBg.right()-sliderBg.height()-1, sliderBg.top(), sliderBg.height()+2, sliderBg.height())
            : QRect(sliderBg.left()-1, sliderBg.top(), sliderBg.height()+2, sliderBg.height());
        p.setBrush(node.state ? QColor(0x00,0xe6,0x76) : QColor(0x55,0x55,0x77));
        p.drawRoundedRect(thumb, 4, 4);
    }

    // REGISTER
    if (node.functionId == FN_REGISTER) {
        QFont sf = p.font(); sf.setPointSizeF(8.0/zoom); sf.setBold(true); p.setFont(sf);
        if (node.registerBusWidth > 1 && !node.registerShiftMode) {
            // Bus register: show hex value
            p.setPen(node.busRegValue ? QColor(0x00,0xff,0xaa) : QColor(0x44,0x88,0x66));
            int bits = node.registerBusWidth;
            quint32 val = node.busRegValue;
            QString label = bits <= 8
                ? QString("REG\n0x%1").arg(val & 0xFF, 2, 16, QChar('0')).toUpper()
                : QString("REG\n0x%1").arg(val & 0xFFFF, 4, 16, QChar('0')).toUpper();
            p.drawText(rect, Qt::AlignCenter, label);
            if (node.busRegValue) {
                p.setPen(Qt::NoPen); p.setBrush(QColor(0x00,0xff,0xaa,30));
                p.drawRoundedRect(rect.adjusted(-3,-3,3,3), 7, 7);
            }
        } else {
            p.setPen(node.regValue ? QColor(0x00,0xff,0xaa) : QColor(0x44,0x88,0x66));
            p.drawText(rect, Qt::AlignCenter, QString("REG\n[%1]").arg(node.regValue ? "1" : "0"));
            if (node.regValue) {
                p.setPen(Qt::NoPen); p.setBrush(QColor(0x00,0xff,0xaa,30));
                p.drawRoundedRect(rect.adjusted(-3,-3,3,3), 7, 7);
            }
        }
    }

    // PACK/UNPACK: show packed value on PACK output
    if (node.functionId == FN_PACK && zoom > 0.5f) {
        if (!node.outputBusValues.isEmpty()) {
            quint32 val = node.outputBusValues[0];
            int bits = pinBitWidth(node.outputType(0));
            QString label = bits <= 8
                ? QString("0x%1").arg(val & 0xFF, 2, 16, QChar('0')).toUpper()
                : QString("0x%1").arg(val & 0xFFFF, 4, 16, QChar('0')).toUpper();
            QFont sf = p.font(); sf.setPointSizeF(7.0/zoom); sf.setBold(true); p.setFont(sf);
            p.setPen(QColor(0xcc,0x88,0xff));
            p.drawText(rect, Qt::AlignCenter, label);
        }
    }

    // DELAY pin labels
    if (zoom > 0.5f && node.functionId == FN_DELAY) {
        QFont pf = p.font(); pf.setPointSizeF(std::max(5.0, 6.5/zoom)); pf.setBold(false); p.setFont(pf);
        p.setPen(QColor(Theme::TEXT_MUTED));
        QPointF in0  = inputPinPos(node, 0);
        p.drawText(QRectF(in0.x()+4, in0.y()-8, 30, 16), Qt::AlignLeft|Qt::AlignVCenter, "IN");
        if (node.numOutputs == 1) {
            QPointF out0 = outputPinPos(node, 0);
            p.drawText(QRectF(out0.x()-34, out0.y()-8, 30, 16), Qt::AlignRight|Qt::AlignVCenter, "OUT");
        } else {
            // Pipeline mode: label each output with its delay
            for (int i = 0; i < node.numOutputs; ++i) {
                QPointF op = outputPinPos(node, i);
                p.drawText(QRectF(op.x()-40, op.y()-8, 36, 16), Qt::AlignRight|Qt::AlignVCenter,
                           QString("×%1").arg(i+1));
            }
        }
    }

    // REGISTER pin labels
    if (zoom > 0.5f && node.functionId == FN_REGISTER) {
        QFont pf = p.font(); pf.setPointSizeF(std::max(5.0, 6.5/zoom)); pf.setBold(false); p.setFont(pf);
        p.setPen(QColor(Theme::TEXT_MUTED));
        if (node.numInputs > 0) {
            QPointF pp = inputPinPos(node, 0);
            p.drawText(QRectF(pp.x()+4, pp.y()-8, 36, 16), Qt::AlignLeft|Qt::AlignVCenter, "CLK");
        }
        if (node.numInputs > 1) {
            QPointF pp = inputPinPos(node, 1);
            p.drawText(QRectF(pp.x()+4, pp.y()-8, 36, 16), Qt::AlignLeft|Qt::AlignVCenter,
                       node.registerShiftMode ? "SIN" : "DAT");
        }
        if (node.registerHasReset && node.numInputs > 2) {
            QPointF pp = inputPinPos(node, 2);
            p.drawText(QRectF(pp.x()+4, pp.y()-8, 36, 16), Qt::AlignLeft|Qt::AlignVCenter,
                       node.registerResetAsync ? "RST!" : "RST");
        }
        if (node.numOutputs > 0) {
            QPointF pp = outputPinPos(node, 0);
            p.drawText(QRectF(pp.x()-34, pp.y()-8, 30, 16), Qt::AlignRight|Qt::AlignVCenter, "Q");
        }
        if (node.registerShiftMode) {
            for (int i = 1; i < node.numOutputs; ++i) {
                QPointF pp = outputPinPos(node, i);
                p.drawText(QRectF(pp.x()-40, pp.y()-8, 36, 16), Qt::AlignRight|Qt::AlignVCenter,
                           QString("Q%1").arg(i));
            }
        }
    }

    // CLOCK pin labels
    if (zoom > 0.5f && node.functionId == FN_CLOCK) {
        QFont pf = p.font(); pf.setPointSizeF(std::max(5.0, 6.5/zoom)); pf.setBold(false); p.setFont(pf);
        p.setPen(QColor(Theme::TEXT_MUTED));
        if (node.clockHasEnable && node.numInputs > 0) {
            QPointF pp = inputPinPos(node, 0);
            p.drawText(QRectF(pp.x()+4, pp.y()-8, 28, 16), Qt::AlignLeft|Qt::AlignVCenter, "EN");
        }
        if (node.clockHasInvQ && node.numOutputs > 1) {
            QPointF pp = outputPinPos(node, 1);
            p.drawText(QRectF(pp.x()-30, pp.y()-8, 26, 16), Qt::AlignRight|Qt::AlignVCenter, "Q̄");
        }
    }

    drawInputPins(p, node, s, zoom);
    drawOutputPins(p, node, s, zoom);
}