#pragma once

#include <QPainter>
#include <QVector>
#include <QRectF>
#include "../../core/Node.h"
#include "../../core/Connection.h"
#include "../../core/PinType.h"

struct CanvasRenderState {
    // Snap
    bool    snapActive     = false;
    int     snapToNodeId   = -1;
    int     snapToPinIndex = -1;
    bool    snapToIsOutput = false;
    QPointF snapPinPos;

    // Hover
    int     hoveredNodeId    = -1;
    int     hoveredPinIndex  = -1;
    bool    hoveredPinOutput = false;

    // Temp connection
    bool    isConnecting         = false;
    bool    isReconnecting       = false;
    QPointF connectionStartPos;
    QPointF currentMouseScenePos;

    // Selection rect
    bool    isSelecting    = false;
    QPointF selectionStart; // scene coords
    QPointF selectionEnd;   // scene coords
};

// ─────────────────────────────────────────────
//  CanvasRenderer  (Single Responsibility)
//
//  Pure drawing: no state mutation, no events.
//  Receives everything it needs as parameters.
// ─────────────────────────────────────────────
class CanvasRenderer {
public:
    // Coordinate transforms (need zoom + offset)
    static QPointF toScene(const QPointF& viewPos, const QPointF& viewOffset, float zoom);
    static QPointF toView (const QPointF& scenePos,const QPointF& viewOffset, float zoom);

    static QPointF outputPinPos(const Node& n, int idx);
    static QPointF inputPinPos (const Node& n, int idx);

    // Full frame render
    static void render(QPainter& p,
                       const QRect& viewport,
                       const QVector<Node>& nodes,
                       const QVector<Connection>& connections,
                       const QPointF& viewOffset,
                       float zoom,
                       const CanvasRenderState& state);

private:
    static void drawGrid        (QPainter& p, const QRect& vp, const QPointF& vo, float zoom);
    static void drawOrigin      (QPainter& p);
    static void drawConnections (QPainter& p, const QVector<Node>& nodes,
                                 const QVector<Connection>& conns, float zoom,
                                 const QRectF& visibleScene);
    static void drawTempConn    (QPainter& p, const CanvasRenderState& s, float zoom);
    static void drawNode        (QPainter& p, const Node& n, const CanvasRenderState& s, float zoom);
    static void drawSelectionRect(QPainter& p, const CanvasRenderState& s, float zoom);
    static void drawSeg7        (QPainter& p, const Node& n, const QRect& rect);
    static void drawNodeLabel   (QPainter& p, const Node& n, const QRect& rect, float zoom);
    static void drawInputPins   (QPainter& p, const Node& n, const CanvasRenderState& s, float zoom);
    static void drawOutputPins  (QPainter& p, const Node& n, const CanvasRenderState& s, float zoom);
};
