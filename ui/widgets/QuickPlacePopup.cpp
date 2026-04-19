#include "QuickPlacePopup.h"
#include "../../simulation/FunctionRegistry.h"
#include <QVBoxLayout>
#include <QLabel>
#include <QKeyEvent>
#include <QApplication>
#include <QScreen>

QuickPlacePopup::QuickPlacePopup(QWidget* parent)
    : QFrame(parent, Qt::Popup | Qt::FramelessWindowHint)
{
    setObjectName("quickPlaceFrame");
    setFocusPolicy(Qt::StrongFocus);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(8, 8, 8, 8);
    lay->setSpacing(6);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText("🔍  Rechercher un composant…");
    m_search->setClearButtonEnabled(true);
    lay->addWidget(m_search);

    m_list = new QListWidget(this);
    m_list->setFixedHeight(220);
    m_list->setFrameShape(QFrame::NoFrame);
    lay->addWidget(m_list);

    auto* hint = new QLabel("↵ Placer  ·  Échap Annuler", this);
    hint->setAlignment(Qt::AlignCenter);
    lay->addWidget(hint);

    setMinimumWidth(260);
    adjustSize();

    connect(m_search, &QLineEdit::textChanged, this, &QuickPlacePopup::onSearchChanged);
    connect(m_list, &QListWidget::itemActivated,    this, &QuickPlacePopup::onItemActivated);
    connect(m_list, &QListWidget::itemDoubleClicked,this, &QuickPlacePopup::onItemActivated);

    m_search->installEventFilter(this);
    m_list->installEventFilter(this);
}

void QuickPlacePopup::showAt(const QPointF& scenePos, const QPointF& viewPos,
                              bool fromConn, int fromNodeId, int fromOutputIdx,
                              bool fromInput, int fromInputIndex)
{
    m_scenePos        = scenePos;
    m_fromConnection  = fromConn;
    m_fromNodeId      = fromNodeId;
    m_fromOutputIndex = fromOutputIdx;
    m_fromInput       = fromInput;
    m_fromInputIndex  = fromInputIndex;

    m_search->clear();
    populate("");

    QWidget* p = parentWidget();
    QPoint globalPos = p ? p->mapToGlobal(viewPos.toPoint()) : viewPos.toPoint();
    globalPos += QPoint(10, 10);

    QRect screen = QApplication::primaryScreen()
                       ? QApplication::primaryScreen()->availableGeometry()
                       : QRect(0, 0, 1920, 1080);
    if (globalPos.x() + width()  > screen.right())
        globalPos.setX(screen.right() - width() - 4);
    if (globalPos.y() + height() > screen.bottom())
        globalPos.setY(globalPos.y() - height() - 20);

    move(globalPos);
    QFrame::show();
    m_search->setFocus();
    if (m_list->count() > 0) m_list->setCurrentRow(0);
}

void QuickPlacePopup::hide() { QFrame::hide(); }

void QuickPlacePopup::populate(const QString& filter) {
    m_list->clear();
    QString f = filter.toLower().trimmed();
    bool needsInputs = m_fromConnection && !m_fromInput;

    for (const Function& fn : FunctionRegistry::instance().functions()) {
        if (needsInputs && fn.numInputs == 0) continue;
        if (f.isEmpty() || fn.name.toLower().contains(f)) {
            auto* item = new QListWidgetItem(fn.name);
            item->setData(Qt::UserRole, fn.functionId);
            item->setForeground(fn.color.lighter(180));
            m_list->addItem(item);
        }
    }
    if (m_list->count() > 0) m_list->setCurrentRow(0);
}

void QuickPlacePopup::onSearchChanged(const QString& text) { populate(text); }

void QuickPlacePopup::onItemActivated(QListWidgetItem* item) {
    if (!item) return;
    QString name = item->text();
    hide();
    emit functionChosen(name, m_scenePos, m_fromConnection,
                        m_fromNodeId, m_fromOutputIndex,
                        m_fromInput, m_fromInputIndex);
}

void QuickPlacePopup::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Escape) { hide(); emit cancelled(); return; }
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        onItemActivated(m_list->currentItem()); return;
    }
    if (e->key() == Qt::Key_Down) {
        int r = m_list->currentRow() + 1;
        if (r < m_list->count()) m_list->setCurrentRow(r);
        return;
    }
    if (e->key() == Qt::Key_Up) {
        int r = m_list->currentRow() - 1;
        if (r >= 0) m_list->setCurrentRow(r);
        return;
    }
    QFrame::keyPressEvent(e);
}

bool QuickPlacePopup::eventFilter(QObject* o, QEvent* e) {
    if (e->type() == QEvent::KeyPress) {
        keyPressEvent(static_cast<QKeyEvent*>(e));
        return true;
    }
    return QFrame::eventFilter(o, e);
}