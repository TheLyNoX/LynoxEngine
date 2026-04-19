#pragma once

#include <QWidget>
#include <QVector>
#include <QMap>
#include <QSet>
#include "../../core/Node.h"
#include "../../core/Function.h"
#include "../../core/Connection.h"
#include "../../simulation/LutCache.h"
#include "CanvasRenderer.h"
#include "QuickPlacePopup.h"

// ─────────────────────────────────────────────
//  GridWidget  (Coordinator / Controller)
//
//  Thin layer: owns state, delegates rendering
//  to CanvasRenderer and propagation to
//  SignalPropagator + LutCache.
// ─────────────────────────────────────────────
class GridWidget : public QWidget {
    Q_OBJECT
public:
    explicit GridWidget(QWidget* parent = nullptr);
    explicit GridWidget(Function& functionRef, QWidget* parent = nullptr);

    // ── Public data ──
    Function*           currentFunction = nullptr;
    QVector<Connection> connections;
    QVector<Node>       nodes;
    QPointF             viewOffset;
    float               zoomFactor = 1.0f;

    // ── Node management ──
    void addNode(const Node& node);
    void removeSelectedNodes();
    void updateNodesForFunction(const Function& updatedFunc);
    void removeNodesForFunction(int functionId);

    // ── Simulation ──
    void propagateSignals();

    // Reconstruit la LutCache du graphe principal + toutes les fonctions
    // dont le graphe a changé. À appeler après toute modification structurelle.
    void rebuildLut();

    // ── Copy / Paste ──
    void copySelectedNodes();
    void pasteNodes();

    // ── Undo / Redo ──
    void undo();
    void redo();
    void pushUndoState();

    // ── View ──
    void fitToContent();
    void resetView();
    void showQuickPlace(bool fromConnection = false);

signals:
    void nodeDropped(const QString& functionName, const QPointF& pos);
    void nodeDoubleClicked(const QString& name);
    void statusMessage(const QString& msg);

public slots:
    void onClockTick();

protected:
    void paintEvent      (QPaintEvent*)        override;
    void dragEnterEvent  (QDragEnterEvent*)    override;
    void dropEvent       (QDropEvent*)         override;
    void keyPressEvent   (QKeyEvent*)          override;
    void mousePressEvent (QMouseEvent*)        override;
    void mouseMoveEvent  (QMouseEvent*)        override;
    void mouseReleaseEvent(QMouseEvent*)       override;
    void mouseDoubleClickEvent(QMouseEvent*)   override;
    void wheelEvent      (QWheelEvent*)        override;
    void contextMenuEvent(QContextMenuEvent*)  override;
    void resizeEvent     (QResizeEvent*)       override;

private:
    // ── Coordinate helpers ──
    QPointF toScene(const QPointF& viewPos) const;
    QPointF toView (const QPointF& scenePos) const;
    QPointF mapToGrid(const QPointF& viewPos) const;

    // ── Hit-testing ──
    const Node* getNodeById(int id) const;
    Node*       getNodeByIdMut(int id);
    const Node* getNodeAtPinScene(const QPointF& sp, bool isOutput, int& pinIndex) const;
    int         getNodeIndexAt(const QPointF& scenePos) const;

    bool findNearestPin(const QPointF& scenePos, bool isOutput,
                        int& outNodeId, int& outPinIndex, QPointF& outPinPos) const;

    bool connectionHitTest(const Connection& c, const QPointF& scenePos, double threshold) const;

    // ── Quick Place handler ──
    void onQuickPlaceChosen(const QString& funcName, const QPointF& scenePos,
                            bool autoConnect, int fromNodeId, int fromOutputIndex,
                            bool fromInput, int fromInputIndex);

    // ── Interaction state ──
    bool    dragging          = false;
    int     draggingNodeIndex = -1;
    QPointF dragStartPos;
    QMap<int, QPointF> selectedNodeStartPositions;

    bool    isPanning  = false;
    QPointF lastPanPos;

    bool    isSelecting    = false;
    QPointF selectionStart;  // view coords
    QPointF selectionEnd;    // view coords

    bool    isConnecting           = false;
    int     connectFromNodeId      = -1;
    int     connectFromOutputIndex = -1;
    bool    connectFromIsInput     = false;
    int     connectFromInputIndex  = -1;
    QPointF connectionStartPos;   // scene coords
    QPointF currentMousePos;      // view coords

    bool    isReconnecting      = false;
    int     reconnectConnIndex  = -1;
    bool    reconnectFromOutput = false;

    static constexpr float SNAP_RADIUS_PX = 24.f;
    bool    snapActive     = false;
    int     snapToNodeId   = -1;
    int     snapToPinIndex = -1;
    bool    snapToIsOutput = false;
    QPointF snapPinPos;

    int     hoveredNodeId    = -1;
    int     hoveredPinIndex  = -1;
    bool    hoveredPinOutput = false;

    // ── Undo stack ──
    struct CanvasState { QVector<Node> nodes; QVector<Connection> connections; };
    QVector<CanvasState> undoStack;
    QVector<CanvasState> redoStack;
    static constexpr int MAX_UNDO = 50;

    // ── Clipboard ──
    QVector<Node>       clipboard;
    QVector<Connection> clipboardConns;

    // ── Quick Place ──
    QuickPlacePopup* m_quickPlace = nullptr;

    // ── LUT cache du graphe principal ──
    LutCache m_lut;

    // ── Update coalescing (perf) ──
    bool m_updatePending = false;
    void scheduleUpdate();
};