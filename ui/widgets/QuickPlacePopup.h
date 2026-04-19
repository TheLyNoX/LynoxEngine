#pragma once

#include <QFrame>
#include <QLineEdit>
#include <QListWidget>
#include <QPointF>

// ─────────────────────────────────────────────
//  QuickPlacePopup  (extracted from GridWidget)
// ─────────────────────────────────────────────
class QuickPlacePopup : public QFrame {
    Q_OBJECT
public:
    explicit QuickPlacePopup(QWidget* parent = nullptr);

    void showAt(const QPointF& scenePos, const QPointF& viewPos,
                bool fromConnection, int fromNodeId, int fromOutputIndex,
                bool fromInput = false, int fromInputIndex = -1);
    void hide();

    QPointF targetScenePos()    const { return m_scenePos; }
    bool    isFromConnection()  const { return m_fromConnection; }
    int     fromNodeId()        const { return m_fromNodeId; }
    int     fromOutputIndex()   const { return m_fromOutputIndex; }

signals:
    void functionChosen(const QString& name, const QPointF& scenePos,
                        bool autoConnect, int fromNodeId, int fromOutputIndex,
                        bool fromInput, int fromInputIndex);
    void cancelled();

protected:
    void keyPressEvent(QKeyEvent* e)        override;
    bool eventFilter(QObject* o, QEvent* e) override;

private slots:
    void onSearchChanged(const QString& text);
    void onItemActivated(QListWidgetItem* item);

private:
    void populate(const QString& filter);

    QLineEdit*   m_search   = nullptr;
    QListWidget* m_list     = nullptr;

    QPointF m_scenePos;
    bool    m_fromConnection  = false;
    int     m_fromNodeId      = -1;
    int     m_fromOutputIndex = 0;
    bool    m_fromInput       = false;
    int     m_fromInputIndex  = -1;
};