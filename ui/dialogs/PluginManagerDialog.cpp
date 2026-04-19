#include "PluginManagerDialog.h"
#include "../../plugins/PluginManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidgetItem>
#include <QDialogButtonBox>
#include <QFrame>
#include <QGroupBox>

PluginManagerDialog::PluginManagerDialog(QWidget* parent)
    : QDialog(parent)
{
    buildUi();
    populate();
}

void PluginManagerDialog::buildUi() {
    setWindowTitle("Gestionnaire de plugins");
    setMinimumSize(480, 360);

    auto* lay = new QVBoxLayout(this);
    lay->setSpacing(12);
    lay->setContentsMargins(16, 16, 16, 16);

    auto* title = new QLabel("🧩 Plugins disponibles", this);
    title->setStyleSheet("font-size: 15px; font-weight: 700; color: #e8e8ff;"
                         "text-transform: none; letter-spacing: 0;");
    lay->addWidget(title);

    auto* sep = new QFrame(this);
    sep->setFrameShape(QFrame::HLine);
    lay->addWidget(sep);

    auto* hint = new QLabel("Cochez les plugins à activer. Les changements sont immédiats.", this);
    hint->setStyleSheet("color: #8888aa; font-size: 11px; text-transform: none; font-weight: normal;");
    lay->addWidget(hint);

    m_list = new QListWidget(this);
    m_list->setMinimumHeight(180);
    lay->addWidget(m_list, 1);

    // Description box
    auto* gb = new QGroupBox("Description", this);
    auto* gLay = new QVBoxLayout(gb);
    m_desc = new QLabel("Sélectionnez un plugin pour voir sa description.", gb);
    m_desc->setWordWrap(true);
    m_desc->setStyleSheet("color: #e8e8ff; text-transform: none; font-weight: normal;"
                           "font-size: 12px;");
    gLay->addWidget(m_desc);
    lay->addWidget(gb);

    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(btnBox);

    connect(m_list, &QListWidget::itemChanged, this, &PluginManagerDialog::onItemChanged);
    connect(m_list, &QListWidget::currentItemChanged, this,
        [this](QListWidgetItem* cur, QListWidgetItem*) {
            if (!cur) { m_desc->setText(""); return; }
            QString id = cur->data(Qt::UserRole).toString();
            for (IPlugin* p : PluginManager::instance().allPlugins()) {
                if (p->id() == id) {
                    m_desc->setText(
                        QString("<b>%1</b> v%2<br>%3")
                        .arg(p->displayName(), p->version(), p->description()));
                    return;
                }
            }
        });
}

void PluginManagerDialog::populate() {
    m_list->blockSignals(true);
    m_list->clear();
    for (IPlugin* p : PluginManager::instance().allPlugins()) {
        auto* item = new QListWidgetItem(
            QString("%1  <span style='color:#8888aa'>v%2</span>")
                .arg(p->displayName(), p->version()), m_list);
        item->setData(Qt::UserRole, p->id());
        item->setCheckState(PluginManager::instance().isEnabled(p->id())
                            ? Qt::Checked : Qt::Unchecked);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    }
    m_list->blockSignals(false);
}

void PluginManagerDialog::onItemChanged(QListWidgetItem* item) {
    if (!item) return;
    QString id = item->data(Qt::UserRole).toString();
    PluginManager::instance().setEnabled(id, item->checkState() == Qt::Checked);
    PluginManager::instance().saveState();
}