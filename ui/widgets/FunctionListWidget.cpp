#include "FunctionListWidget.h"
#include "FunctionTreeWidget.h"
#include "../dialogs/FunctionEditDialog.h"
#include "../../simulation/FunctionRegistry.h"
#include "../../Theme.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMenu>
#include <QInputDialog>
#include <QMessageBox>
#include <QLabel>
#include <QFrame>
#include <QPainter>
#include <functional>
#include <algorithm>

FunctionListWidget::FunctionListWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumWidth(220);
    setMaximumWidth(320);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0,0,0,0);
    lay->setSpacing(0);

    auto* header = new QWidget(this);
    header->setStyleSheet("background-color:#1a1a28; border-bottom:1px solid #333355;");
    auto* hLay = new QVBoxLayout(header);
    hLay->setContentsMargins(12,12,12,8);
    hLay->setSpacing(8);

    auto* titleLabel = new QLabel("🔌 Composants", header);
    titleLabel->setStyleSheet("font-size:13px; font-weight:700; color:#e8e8ff;"
                               "text-transform:none; letter-spacing:0;");
    hLay->addWidget(titleLabel);

    auto* searchEdit = new QLineEdit(header);
    searchEdit->setPlaceholderText("🔍 Rechercher...");
    searchEdit->setClearButtonEnabled(true);
    hLay->addWidget(searchEdit);
    lay->addWidget(header);

    treeWidget = new FunctionTreeWidget(this);
    treeWidget->setHeaderHidden(true);
    treeWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    treeWidget->setDragEnabled(true);
    treeWidget->setAcceptDrops(true);
    treeWidget->setDropIndicatorShown(true);
    treeWidget->setDragDropMode(QAbstractItemView::InternalMove);
    treeWidget->setAnimated(true);
    treeWidget->setIndentation(16);
    lay->addWidget(treeWidget, 1);

    auto* footer = new QWidget(this);
    footer->setStyleSheet("background-color:#1a1a28; border-top:1px solid #333355;");
    auto* fLay = new QHBoxLayout(footer);
    fLay->setContentsMargins(8,8,8,8);
    fLay->setSpacing(6);

    auto* addBtn = new QPushButton("+ Porte", footer);
    addBtn->setObjectName("primaryBtn");
    addBtn->setToolTip("Créer une nouvelle porte logique");
    fLay->addWidget(addBtn);

    auto* addFolderBtn = new QPushButton("📁 Dossier", footer);
    fLay->addWidget(addFolderBtn);
    lay->addWidget(footer);

    connect(addBtn,       &QPushButton::clicked,   this, &FunctionListWidget::onAddFunction);
    connect(addFolderBtn, &QPushButton::clicked,   this, &FunctionListWidget::onAddFolder);
    connect(searchEdit,   &QLineEdit::textChanged, this, &FunctionListWidget::onSearchChanged);
    connect(treeWidget,   &QTreeWidget::itemClicked, this, &FunctionListWidget::onItemClicked);
    connect(treeWidget,   &QTreeWidget::itemDoubleClicked, this,
        [this](QTreeWidgetItem* item, int){ emit functionDoubleClicked(item->text(0)); });
    treeWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(treeWidget, &QTreeWidget::customContextMenuRequested,
            this, &FunctionListWidget::onContextMenu);

    refreshFunctionList();
}

void FunctionListWidget::onAddFunction() {
    FunctionEditDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted) return;
    QString name = dlg.getName().trimmed();
    auto& funcs = FunctionRegistry::instance().functions();
    if (!dlg.isNameValid(name, funcs, -1)) {
        QMessageBox::warning(this, "Erreur", "Nom invalide ou déjà utilisé !"); return;
    }
    Function f = dlg.getFunction();
    f.functionId = FunctionRegistry::instance().nextFunctionId();
    f.folderName = "👤 Fonctions utilisateur";
    funcs.push_back(f);
    refreshFunctionList();
}

void FunctionListWidget::onAddFolder() {
    bool ok;
    QString name = QInputDialog::getText(this, "Nouveau dossier", "Nom du dossier :", QLineEdit::Normal, "", &ok);
    if (!ok || name.trimmed().isEmpty()) return;
    for (const Folder& f : FunctionRegistry::instance().folders())
        if (f.name==name) { QMessageBox::warning(this,"Erreur","Ce dossier existe déjà !"); return; }
    FunctionRegistry::instance().folders().push_back({ name, "" });
    refreshFunctionList();
}

void FunctionListWidget::onContextMenu(const QPoint& pos) {
    QTreeWidgetItem* item = treeWidget->itemAt(pos);
    if (!item) return;
    bool isFolder = item->data(0, Qt::UserRole+1).toString()=="folder";
    QMenu menu(this);
    if (isFolder) {
        auto* rename = menu.addAction("✏️ Renommer");
        auto* del    = menu.addAction("🗑 Supprimer");
        if (auto* sel = menu.exec(treeWidget->viewport()->mapToGlobal(pos))) {
            if (sel==rename) emit requestEditFolder(item->text(0));
            else if (sel==del) emit requestDeleteFolder(item->text(0));
        }
    } else {
        int id = item->data(0, Qt::UserRole).toInt();
        const Function* func = FunctionRegistry::instance().findById(id);
        if (!func) return;
        bool builtin = func->functionId < FN_USER_BASE;
        auto* edit = menu.addAction("✏️ Modifier");
        auto* del  = menu.addAction("🗑 Supprimer");
        edit->setEnabled(!builtin); del->setEnabled(!builtin);
        menu.addSeparator();
        auto* info = menu.addAction(QString("ID:%1 E:%2 S:%3")
            .arg(func->functionId).arg(func->numInputs).arg(func->numOutputs));
        info->setEnabled(false);
        if (auto* sel = menu.exec(treeWidget->viewport()->mapToGlobal(pos))) {
            if (sel==edit) emit requestEditFunction(*func);
            else if (sel==del) emit requestDeleteFunction(func->functionId);
        }
    }
}

void FunctionListWidget::onSearchChanged(const QString& text) {
    QString t = text.toLower().trimmed();
    QTreeWidgetItemIterator it(treeWidget);
    while (*it) {
        QTreeWidgetItem* item = *it;
        bool isFolder = item->data(0,Qt::UserRole+1).toString()=="folder";
        if (!isFolder) item->setHidden(!t.isEmpty() && !item->text(0).toLower().contains(t));
        ++it;
    }
    if (!t.isEmpty()) treeWidget->expandAll();
}

void FunctionListWidget::onItemClicked(QTreeWidgetItem* item, int) {
    int id = item->data(0, Qt::UserRole).toInt();
    const Function* f = FunctionRegistry::instance().findById(id);
    if (f) emit functionSelected(*f);
}

void FunctionListWidget::refreshFunctionList() {
    treeWidget->clear();
    auto& funcs   = FunctionRegistry::instance().functions();
    auto& folders = FunctionRegistry::instance().folders();

    QMap<QString, QList<const Folder*>>   byParent;
    QMap<QString, QList<const Function*>> byFolder;
    for (const Folder&   f : folders) byParent[f.parentFolder].append(&f);
    for (const Function& f : funcs)   byFolder[f.folderName].append(&f);

    std::function<void(const QString&, QTreeWidgetItem*)> addItems =
        [&](const QString& parent, QTreeWidgetItem* parentItem)
    {
        auto foldList = byParent[parent];
        std::sort(foldList.begin(), foldList.end(), [](auto a, auto b){ return a->index<b->index; });
        for (const Folder* f : foldList) {
            auto* fi = new QTreeWidgetItem;
            fi->setText(0, f->name);
            fi->setData(0, Qt::UserRole+1, "folder");
            fi->setForeground(0, QColor(0x00,0xbc,0xd4));
            QFont font=fi->font(0); font.setBold(true); fi->setFont(0,font);
            if (parentItem) parentItem->addChild(fi); else treeWidget->addTopLevelItem(fi);
            addItems(f->name, fi);
        }
        auto funcList = byFolder[parent];
        std::sort(funcList.begin(), funcList.end(), [](auto a, auto b){ return a->index<b->index; });
        for (const Function* f : funcList) {
            auto* item = new QTreeWidgetItem;
            item->setText(0, f->name);
            item->setData(0, Qt::UserRole, f->functionId);
            QPixmap px(12,12); px.fill(Qt::transparent);
            QPainter p(&px); p.setRenderHint(QPainter::Antialiasing);
            p.setBrush(f->color); p.setPen(QPen(f->color.darker(150),1));
            p.drawRoundedRect(1,1,10,10,3,3);
            item->setIcon(0, QIcon(px));
            item->setToolTip(0, QString("Entrées:%1 Sorties:%2").arg(f->numInputs).arg(f->numOutputs));
            if (f->functionId<FN_USER_BASE) item->setForeground(0, QColor(0x88,0x88,0xaa));
            if (parentItem) parentItem->addChild(item); else treeWidget->addTopLevelItem(item);
        }
    };
    addItems("", nullptr);
    treeWidget->expandAll();
}

void FunctionListWidget::updateParentAndIndex() {
    auto& funcs   = FunctionRegistry::instance().functions();
    auto& folders = FunctionRegistry::instance().folders();

    std::function<void(QTreeWidgetItem*, const QString&)> recurse =
        [&](QTreeWidgetItem* item, const QString& parentName) {
        bool isFolder = item->data(0,Qt::UserRole+1).toString()=="folder";
        QString name  = item->text(0);
        if (isFolder) { for (Folder& f : folders) if (f.name==name) { f.parentFolder=parentName; break; } }
        else          { for (Function& f : funcs)  if (f.name==name) { f.folderName=parentName; break; } }
        for (int i=0; i<item->childCount(); ++i) {
            auto* child=item->child(i);
            QString cn=child->text(0);
            bool cf=child->data(0,Qt::UserRole+1).toString()=="folder";
            if (cf) { for (Folder& f : folders)   if (f.name==cn) { f.index=i; break; } }
            else    { for (Function& f : funcs)    if (f.name==cn) { f.index=i; break; } }
            recurse(child, name);
        }
    };
    for (int i=0; i<treeWidget->topLevelItemCount(); ++i) {
        auto* item=treeWidget->topLevelItem(i);
        QString name=item->text(0);
        bool isFolder=item->data(0,Qt::UserRole+1).toString()=="folder";
        if (isFolder) { for (Folder& f : folders)   if (f.name==name) { f.index=i; f.parentFolder=""; break; } }
        else          { for (Function& f : funcs)    if (f.name==name) { f.index=i; f.folderName=""; break; } }
        recurse(item, "");
    }
}