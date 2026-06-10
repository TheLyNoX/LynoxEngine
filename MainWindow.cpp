#include "MainWindow.h"
#include "ui/dialogs/FunctionEditDialog.h"
#include "ui/dialogs/PluginManagerDialog.h"
#include "simulation/FunctionRegistry.h"
#include "serialization/ProjectSerializer.h"
#include "settings/AppSettings.h"
#include "settings/SettingsDialog.h"
#include "core/PinType.h"
#include "Theme.h"

#include <QSplitter>
#include <QCloseEvent>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QFileDialog>
#include <QStatusBar>
#include <QTimer>
#include <QFileInfo>
#include <QMessageBox>
#include <QInputDialog>
#include <QTabBar>
#include <QLineEdit>
#include <QPainter>
#include <algorithm>

// Declared in main.cpp
void resetBuiltinFunctions();

// ─────────────────────────────────────────────
//  Constructor
// ─────────────────────────────────────────────
MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setMinimumSize(1100, 700);
    resize(1280, 800);

    buildMenuBar();

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(1);

    functionListWidget = new FunctionListWidget(this);
    splitter->addWidget(functionListWidget);

    tabWidget = new QTabWidget(this);
    tabWidget->setTabsClosable(true);
    tabWidget->setMovable(true);
    tabWidget->setDocumentMode(true);

    mainGridWidget = new GridWidget(this);
    connect(mainGridWidget, &GridWidget::nodeDoubleClicked,
            this, static_cast<void(MainWindow::*)(const QString&)>(&MainWindow::openFunctionTab));
    connect(mainGridWidget, &GridWidget::statusMessage, this, &MainWindow::showStatusMessage);

    tabWidget->addTab(mainGridWidget, "🖥 Viewport");
    tabWidget->tabBar()->setTabButton(0, QTabBar::RightSide, nullptr);

    connect(tabWidget, &QTabWidget::tabCloseRequested, this, [this](int idx) {
        if (idx > 0) { auto* w=tabWidget->widget(idx); tabWidget->removeTab(idx); w->deleteLater(); }
    });
    connect(tabWidget, &QTabWidget::currentChanged, this, &MainWindow::onTabChanged);

    splitter->addWidget(tabWidget);
    splitter->setSizes({ 240, 1040 });
    setCentralWidget(splitter);

    connect(mainGridWidget, &GridWidget::nodeDropped, this, &MainWindow::onNodeDropped);
    connect(functionListWidget, &FunctionListWidget::requestEditFunction,   this, &MainWindow::editFunction);
    connect(functionListWidget, &FunctionListWidget::requestDeleteFunction, this, &MainWindow::deleteFunction);
    connect(functionListWidget, &FunctionListWidget::requestEditFolder,     this, &MainWindow::editFolder);
    connect(functionListWidget, &FunctionListWidget::requestDeleteFolder,   this, &MainWindow::deleteFolder);
    connect(functionListWidget, &FunctionListWidget::functionDoubleClicked, this,
        [this](const QString& name) {
            const Function* f = FunctionRegistry::instance().findById(0);
            f = nullptr;
            for (const Function& fn : FunctionRegistry::instance().functions())
                if (fn.name==name && fn.functionId>=FN_USER_BASE) { f=&fn; break; }
            if (f) openFunctionTab(*f);
        });

    // Clock timer
    clockTimer = new QTimer(this);
    clockTimer->setInterval(int(AppSettings::instance().clockTickSeconds() * 1000));
    connect(&AppSettings::instance(), &AppSettings::clockTickSecondsChanged, this,
        [this](double secs) {
            bool running = clockTimer->isActive();
            if (running) clockTimer->stop();
            clockTimer->setInterval(int(secs * 1000));
            if (running) clockTimer->start();
        });
    connect(clockTimer, &QTimer::timeout, this, [this]() {
        for (int i=0; i<tabWidget->count(); ++i)
            if (auto* gw=qobject_cast<GridWidget*>(tabWidget->widget(i)))
                gw->onClockTick();
    });

    buildStatusBar();
    updateWindowTitle();
}

// ─────────────────────────────────────────────
//  Menu bar
// ─────────────────────────────────────────────
void MainWindow::buildMenuBar() {
    auto* mb = menuBar();

    // File
    auto* fileMenu = mb->addMenu("&Fichier");
    auto* actNew   = fileMenu->addAction("&Nouveau");    actNew->setShortcut(QKeySequence::New);
    auto* actOpen  = fileMenu->addAction("&Ouvrir…");   actOpen->setShortcut(QKeySequence::Open);
    fileMenu->addSeparator();
    auto* actSave   = fileMenu->addAction("&Enregistrer"); actSave->setShortcut(QKeySequence::Save);
    auto* actSaveAs = fileMenu->addAction("Enregistrer &sous…"); actSaveAs->setShortcut(QKeySequence::SaveAs);
    fileMenu->addSeparator();
    auto* actExport = fileMenu->addAction("📷 Exporter en image…");
    fileMenu->addSeparator();
    auto* actQuit   = fileMenu->addAction("Quitter"); actQuit->setShortcut(QKeySequence::Quit);

    connect(actNew,    &QAction::triggered, this, &MainWindow::newFile);
    connect(actOpen,   &QAction::triggered, this, [this](){
        QString f = QFileDialog::getOpenFileName(this,"Ouvrir","","LogicSim (*.lsim *.sav)");
        if (!f.isEmpty()) loadFromFile(f);
    });
    connect(actSave,   &QAction::triggered, this, &MainWindow::save);
    connect(actSaveAs, &QAction::triggered, this, &MainWindow::saveAs);
    connect(actExport, &QAction::triggered, this, &MainWindow::exportToImage);
    connect(actQuit,   &QAction::triggered, this, &QWidget::close);

    // Edit
    auto* editMenu = mb->addMenu("&Édition");
    auto* actUndo  = editMenu->addAction("↩ Annuler");  actUndo->setShortcut(QKeySequence::Undo);
    auto* actRedo  = editMenu->addAction("↪ Rétablir"); actRedo->setShortcut(QKeySequence::Redo);
    editMenu->addSeparator();
    auto* actCopy  = editMenu->addAction("Copier");  actCopy->setShortcut(QKeySequence::Copy);
    auto* actPaste = editMenu->addAction("Coller");  actPaste->setShortcut(QKeySequence::Paste);
    editMenu->addSeparator();
    auto* actSelAll = editMenu->addAction("Tout sélectionner"); actSelAll->setShortcut(QKeySequence::SelectAll);
    auto* actDel    = editMenu->addAction("Supprimer la sélection"); actDel->setShortcut(Qt::Key_Delete);

    connect(actUndo,   &QAction::triggered, this, [this](){ if (auto* gw=activeGrid()) gw->undo(); });
    connect(actRedo,   &QAction::triggered, this, [this](){ if (auto* gw=activeGrid()) gw->redo(); });
    connect(actCopy,   &QAction::triggered, this, [this](){ if (auto* gw=activeGrid()) gw->copySelectedNodes(); });
    connect(actPaste,  &QAction::triggered, this, [this](){ if (auto* gw=activeGrid()) gw->pasteNodes(); });
    connect(actSelAll, &QAction::triggered, this, [this](){
        if (auto* gw=activeGrid()) { for (Node& n : gw->nodes) n.isSelected=true; gw->update(); }
    });
    connect(actDel,    &QAction::triggered, this, [this](){ if (auto* gw=activeGrid()) gw->removeSelectedNodes(); });

    // View
    auto* viewMenu = mb->addMenu("&Vue");
    auto* actFit   = viewMenu->addAction("⊡ Ajuster la vue"); actFit->setShortcut(Qt::Key_F);
    auto* actReset = viewMenu->addAction("🏠 Vue initiale");  actReset->setShortcut(Qt::Key_Home);
    viewMenu->addSeparator();
    auto* actClock = viewMenu->addAction("⏱ Activer l'horloge"); actClock->setCheckable(true);
    viewMenu->addSeparator();
    auto* actAbout = viewMenu->addAction("ℹ️ À propos");

    connect(actFit,   &QAction::triggered, this, [this](){ if (auto* gw=activeGrid()) gw->fitToContent(); });
    connect(actReset, &QAction::triggered, this, [this](){ if (auto* gw=activeGrid()) gw->resetView(); });
    connect(actClock, &QAction::toggled,   this, &MainWindow::toggleClock);
    connect(actAbout, &QAction::triggered, this, &MainWindow::showAbout);

    // Tools
    auto* toolsMenu   = mb->addMenu("&Outils");
    auto* actSettings = toolsMenu->addAction("⚙️ Paramètres…");
    auto* actPlugins  = toolsMenu->addAction("🧩 Plugins…");
    connect(actSettings, &QAction::triggered, this, &MainWindow::showSettings);
    connect(actPlugins,  &QAction::triggered, this, &MainWindow::showPluginManager);
}

GridWidget* MainWindow::createGridForFunction(int functionId) {
    GridWidget* gw;
    if (functionId < 0) {
        gw = new GridWidget(this);
    } else {
        Function* f = FunctionRegistry::instance().findById(functionId);
        if (!f) return new GridWidget(this);
        gw = new GridWidget(*f, this);
    }
    connect(gw, &GridWidget::nodeDropped,      this, &MainWindow::onNodeDropped);
    connect(gw, &GridWidget::nodeDoubleClicked,
            this, static_cast<void(MainWindow::*)(const QString&)>(&MainWindow::openFunctionTab));
    connect(gw, &GridWidget::statusMessage,    this, &MainWindow::showStatusMessage);
    return gw;
}

// ─────────────────────────────────────────────
//  Status bar
// ─────────────────────────────────────────────
void MainWindow::buildStatusBar() {
    statusLabel = new QLabel("Prêt", this);
    statusLabel->setMinimumWidth(200);
    statusBar()->addWidget(statusLabel, 1);
}
void MainWindow::showStatusMessage(const QString& msg) {
    statusLabel->setText(msg);
    QTimer::singleShot(3000, this, [this](){ statusLabel->setText("Prêt"); });
}

void MainWindow::onTabChanged(int idx) {
    if (auto* gw=qobject_cast<GridWidget*>(tabWidget->widget(idx)))
        { gw->propagateSignals(); gw->update(); }
}

// ─────────────────────────────────────────────
//  Node dropped
// ─────────────────────────────────────────────
void MainWindow::onNodeDropped(const QString& funcName, const QPointF& gridPos) {
    auto* target = qobject_cast<GridWidget*>(tabWidget->currentWidget());
    if (!target) target = mainGridWidget;

    const Function* func = nullptr;
    for (const Function& f : FunctionRegistry::instance().functions())
        if (f.name==funcName) { func=&f; break; }
    if (!func) return;

    if (target->currentFunction && func->functionId==target->currentFunction->functionId) {
        showStatusMessage(tr("Impossible : récursion interdite")); return;
    }

    Node node;
    node.id         = FunctionRegistry::instance().nextNodeId();
    node.functionId = func->functionId;
    node.name       = func->name;
    node.color      = func->color;
    node.numInputs  = func->numInputs;
    node.numOutputs = func->numOutputs;
    node.x          = int(gridPos.x());
    node.y          = int(gridPos.y());
    node.width      = (func->functionId==FN_REROUTE||func->functionId==FN_LAMP||
                       func->functionId==FN_SWITCH||func->functionId==FN_CLOCK) ? 1 : 2;
    node.height     = std::max(1, std::max(func->numInputs, func->numOutputs));
    node.inputSignals.resize(node.numInputs, false);
    node.outputSignals.resize(node.numOutputs, false);
    node.inputBusValues.resize(node.numInputs, 0);
    node.outputBusValues.resize(node.numOutputs, 0);

    // Copier les types de pins depuis le template Function
    if (func->inputPinTypes.size() == node.numInputs)
        node.inputPinTypes = func->inputPinTypes;
    else
        node.inputPinTypes.fill(PinTypeId::Bit1, node.numInputs);

    if (func->outputPinTypes.size() == node.numOutputs)
        node.outputPinTypes = func->outputPinTypes;
    else
        node.outputPinTypes.fill(PinTypeId::Bit1, node.numOutputs);

    if (target->currentFunction) target->currentFunction->nodes.append(node);
    target->addNode(node);
    markModified();
    showStatusMessage(QString("Ajouté : %1").arg(funcName));
}

// ─────────────────────────────────────────────
//  Edit / Delete function
// ─────────────────────────────────────────────
void MainWindow::editFunction(const Function& func) {
    while (true) {
        FunctionEditDialog dlg(func, this);
        if (dlg.exec()!=QDialog::Accepted) break;

        Function upd = dlg.getFunction();
        upd.nodes=func.nodes; upd.connections=func.connections;
        upd.zoomFactor=func.zoomFactor; upd.viewOffset=func.viewOffset;
        upd.functionId=func.functionId; upd.index=func.index; upd.folderName=func.folderName;

        QString newName = upd.name.trimmed();
        bool dup = false;
        for (const Function& f : FunctionRegistry::instance().functions())
            if (f.functionId!=upd.functionId && f.name==newName) { dup=true; break; }
        if (newName.isEmpty()||dup) { QMessageBox::warning(this,"Erreur","Nom invalide ou déjà utilisé !"); continue; }

        for (int i=0; i<tabWidget->count(); ++i)
            if (tabWidget->tabText(i)==func.name) { tabWidget->setTabText(i,upd.name); break; }

        // Sync input/output nodes
        int cIn=0, cOut=0;
        for (const Node& n : upd.nodes) {
            if (n.functionId==FN_INPUT)  cIn++;
            if (n.functionId==FN_OUTPUT) cOut++;
        }
        int nodeId = FunctionRegistry::instance().nextNodeId();
        for (int i=cIn; i<upd.numInputs; ++i) {
            Node n; n.id=nodeId++; n.functionId=FN_INPUT;
            n.name = (i < upd.inputPinNames.size()) ? upd.inputPinNames[i] : QString("In %1").arg(i);
            n.x=0; n.y=i*2;
            n.width=2; n.height=1; n.numInputs=0; n.numOutputs=1;
            n.outputSignals={false};
            n.outputPinTypes={upd.inputPinTypes.size()>i ? upd.inputPinTypes[i] : PinTypeId::Bit1};
            n.color=QColor(0x27,0xae,0x60); upd.nodes.append(n);
        }
        for (int i=upd.nodes.size()-1; i>=0 && cIn>upd.numInputs; --i)
            if (upd.nodes[i].functionId==FN_INPUT) { upd.nodes.removeAt(i); cIn--; }
        for (int i=cOut; i<upd.numOutputs; ++i) {
            Node n; n.id=nodeId++; n.functionId=FN_OUTPUT;
            n.name = (i < upd.outputPinNames.size()) ? upd.outputPinNames[i] : QString("Out %1").arg(i);
            n.x=10; n.y=i*2;
            n.width=2; n.height=1; n.numInputs=1; n.numOutputs=0;
            n.inputSignals={false};
            n.inputPinTypes={upd.outputPinTypes.size()>i ? upd.outputPinTypes[i] : PinTypeId::Bit1};
            n.color=QColor(0xc0,0x39,0x2b); upd.nodes.append(n);
        }
        for (int i=upd.nodes.size()-1; i>=0 && cOut>upd.numOutputs; --i)
            if (upd.nodes[i].functionId==FN_OUTPUT) { upd.nodes.removeAt(i); cOut--; }

        // ── CORRECTIF : synchroniser les types des nodes internes ──────────
        // Les FN_INPUT/FN_OUTPUT existants doivent refléter les nouveaux types.
        upd.syncInternalNodePinTypes();

        // ── Supprimer les connexions internes devenues invalides ───────────
        // Une connexion est invalide si le type du pin source ≠ type du pin cible.
        // On construit une map id→node pour accès rapide.
        {
            QMap<int, const Node*> nodeMap;
            for (const Node& n : upd.nodes) nodeMap[n.id] = &n;

            upd.connections.erase(
                std::remove_if(upd.connections.begin(), upd.connections.end(),
                    [&](const Connection& c) {
                        const Node* from = nodeMap.value(c.fromNodeId, nullptr);
                        const Node* to   = nodeMap.value(c.toNodeId,   nullptr);
                        if (!from || !to) return false;
                        PinType outType = from->outputType(c.fromOutputIndex);
                        PinType inType  = to->inputType(c.toInputIndex);
                        return outType != inType;
                    }),
                upd.connections.end()
            );
        }

        for (Function& f : FunctionRegistry::instance().functions()) {
            if (f.functionId==upd.functionId) { f=upd; continue; }
            for (Node& n : f.nodes) if (n.functionId==upd.functionId) {
                n.name=upd.name; n.color=upd.color;
                n.numInputs=upd.numInputs; n.numOutputs=upd.numOutputs;
                n.inputSignals.resize(n.numInputs,false);
                n.outputSignals.resize(n.numOutputs,false);
                n.inputBusValues.resize(n.numInputs,0);
                n.outputBusValues.resize(n.numOutputs,0);
                n.inputPinTypes=upd.inputPinTypes;
                n.outputPinTypes=upd.outputPinTypes;
                n.height=std::max(upd.numInputs,upd.numOutputs);
            }
            // Supprimer les connexions devenues invalides dans ce graphe parent
            QMap<int,const Node*> nm;
            for (const Node& n : f.nodes) nm[n.id]=&n;
            f.connections.erase(std::remove_if(f.connections.begin(),f.connections.end(),
                [&](const Connection& c){
                    const Node* fr=nm.value(c.fromNodeId,nullptr);
                    const Node* to=nm.value(c.toNodeId,nullptr);
                    if(!fr||!to||c.fromOutputIndex>=fr->numOutputs||c.toInputIndex>=to->numInputs) return true;
                    return fr->outputType(c.fromOutputIndex)!=to->inputType(c.toInputIndex);
                }),f.connections.end());
        }
        // Mettre à jour tous les GridWidget ouverts (onglets + graphe principal)
        auto updateGW = [&](GridWidget* gw){ if(gw) gw->updateNodesForFunction(upd); };
        for (int i=0; i<tabWidget->count(); ++i)
            updateGW(qobject_cast<GridWidget*>(tabWidget->widget(i)));
        updateGW(mainGridWidget);

        // Reconstruire les LUTs de toutes les fonctions et du graphe principal
        for (Function& f : FunctionRegistry::instance().functions())
            f.rebuildCache();
        for (int i=0; i<tabWidget->count(); ++i)
            if (auto* gw=qobject_cast<GridWidget*>(tabWidget->widget(i)))
                gw->rebuildLut();
        mainGridWidget->rebuildLut();

        functionListWidget->refreshFunctionList();
        markModified(); break;
    }
}

void MainWindow::deleteFunction(int functionId) {
    if (QMessageBox::question(this,"Supprimer","Supprimer cette porte et tous ses nœuds ?",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;

    QString name;
    auto& funcs = FunctionRegistry::instance().functions();
    for (Function& f : funcs) {
        if (f.functionId==functionId) { name=f.name; continue; }
        f.nodes.erase(std::remove_if(f.nodes.begin(),f.nodes.end(),
            [functionId](const Node& n){ return n.functionId==functionId; }),f.nodes.end());
    }
    funcs.erase(std::remove_if(funcs.begin(),funcs.end(),
        [functionId](const Function& f){ return f.functionId==functionId; }),funcs.end());

    for (int i=0; i<tabWidget->count(); ++i)
        if (tabWidget->tabText(i)==name) { tabWidget->removeTab(i); break; }
    for (int i=0; i<tabWidget->count(); ++i)
        if (auto* gw=qobject_cast<GridWidget*>(tabWidget->widget(i)))
            gw->removeNodesForFunction(functionId);

    functionListWidget->refreshFunctionList();
    markModified();
}

// ─────────────────────────────────────────────
//  Folder operations
// ─────────────────────────────────────────────
void MainWindow::editFolder(const QString& folderName) {
    bool ok;
    QString newName = QInputDialog::getText(this,"Renommer le dossier","Nouveau nom :",
                                             QLineEdit::Normal,folderName,&ok);
    if (!ok||newName.trimmed().isEmpty()) return;
    auto& folders = FunctionRegistry::instance().folders();
    for (const Folder& f : folders)
        if (f.name==newName && f.name!=folderName) { QMessageBox::warning(this,"Erreur","Ce nom existe déjà !"); return; }
    for (Folder& f : folders) {
        if (f.name==folderName)         f.name=newName;
        if (f.parentFolder==folderName) f.parentFolder=newName;
    }
    for (Function& f : FunctionRegistry::instance().functions())
        if (f.folderName==folderName) f.folderName=newName;
    functionListWidget->refreshFunctionList();
    markModified();
}

void MainWindow::deleteFolder(const QString& folderName) {
    if (QMessageBox::question(this,"Supprimer le dossier",
            "Supprimer ce dossier ? Les fonctions seront déplacées à la racine.",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
    auto& folders = FunctionRegistry::instance().folders();
    folders.erase(std::remove_if(folders.begin(),folders.end(),
        [&](const Folder& f){ return f.name==folderName; }),folders.end());
    for (Folder& f : folders) if (f.parentFolder==folderName) f.parentFolder="";
    for (Function& f : FunctionRegistry::instance().functions())
        if (f.folderName==folderName) f.folderName="";
    functionListWidget->refreshFunctionList();
    markModified();
}

// ─────────────────────────────────────────────
//  Open function tab
// ─────────────────────────────────────────────
void MainWindow::openFunctionTab(const Function& func) {
    for (int i=0; i<tabWidget->count(); ++i)
        if (tabWidget->tabText(i)==func.name) { tabWidget->setCurrentIndex(i); return; }

    auto* gw = createGridForFunction(func.functionId);
    Function* srcFunc = FunctionRegistry::instance().findById(func.functionId);
    if (srcFunc) {
        QMap<int,int> idRemap;
        QVector<Node> localNodes = srcFunc->nodes;
        for (Node& n : localNodes) {
            int newId = FunctionRegistry::instance().nextNodeId();
            idRemap[n.id]=newId; n.id=newId;
        }
        QVector<Connection> localConns = srcFunc->connections;
        for (Connection& c : localConns) {
            c.fromNodeId=idRemap.value(c.fromNodeId,c.fromNodeId);
            c.toNodeId  =idRemap.value(c.toNodeId,  c.toNodeId);
        }
        gw->nodes=localNodes; gw->connections=localConns;
        gw->zoomFactor=srcFunc->zoomFactor; gw->viewOffset=srcFunc->viewOffset;
        gw->currentFunction=srcFunc;
    }
    gw->propagateSignals(); gw->update();
    int idx = tabWidget->addTab(gw, func.name);
    tabWidget->setCurrentIndex(idx);
}

void MainWindow::openFunctionTab(const QString& name) {
    for (const Function& f : FunctionRegistry::instance().functions())
        if (f.name==name) { openFunctionTab(f); return; }
}

// ─────────────────────────────────────────────
//  Clock
// ─────────────────────────────────────────────
void MainWindow::toggleClock(bool enabled) {
    if (enabled) clockTimer->start();
    else         clockTimer->stop();
    showStatusMessage(enabled ?
        QString("⏱ Horloge activée (%1 ms)").arg(clockTimer->interval()) :
        "⏱ Horloge désactivée");
}

// ─────────────────────────────────────────────
//  Export to image  — FIXED: use render() not grab()
// ─────────────────────────────────────────────
void MainWindow::exportToImage() {
    auto* gw = activeGrid();
    if (!gw) { showStatusMessage("Aucun viewport actif."); return; }

    QString path = QFileDialog::getSaveFileName(this, "Exporter en image", "",
                                                 "PNG (*.png);;JPEG (*.jpg *.jpeg)");
    if (path.isEmpty()) return;

    // Ensure correct extension
    if (!path.endsWith(".png",Qt::CaseInsensitive) &&
        !path.endsWith(".jpg",Qt::CaseInsensitive) &&
        !path.endsWith(".jpeg",Qt::CaseInsensitive))
        path += ".png";

    QPixmap px(gw->size());
    px.fill(Qt::transparent);
    // render() works even when widget is partially off-screen
    // and correctly composites child widgets
    gw->render(&px);

    if (px.save(path))
        showStatusMessage(QString("Image exportée : %1").arg(QFileInfo(path).fileName()));
    else
        QMessageBox::warning(this, "Erreur", "Impossible d'exporter l'image.\nVérifiez les permissions.");
}

// ─────────────────────────────────────────────
//  Settings / Plugins
// ─────────────────────────────────────────────
void MainWindow::showSettings() {
    SettingsDialog dlg(this);
    dlg.exec();
}

void MainWindow::showPluginManager() {
    PluginManagerDialog dlg(this);
    if (dlg.exec()==QDialog::Accepted || true) {
        functionListWidget->refreshFunctionList();
    }
}

// ─────────────────────────────────────────────
//  About
// ─────────────────────────────────────────────
void MainWindow::showAbout() {
    QMessageBox::about(this, "À propos de LynoxEngine",
        "<h2>🔌 LynoxEngine</h2>"
        "<p>Simulateur de circuits logiques.</p>"
        "<br><b>Raccourcis :</b><br>"
        "F – Ajuster la vue &nbsp;|&nbsp; Home – Réinitialiser<br>"
        "Ctrl+Z/Y – Annuler/Rétablir<br>"
        "Delete – Supprimer<br>"
        "Tab/Espace – Placement rapide<br>"
        "Double-clic sur fil – Supprimer<br>"
        "Ctrl+clic sur extrémité de fil – Rebrancher");
}

// ─────────────────────────────────────────────
//  File operations
// ─────────────────────────────────────────────
void MainWindow::saveToFile(const QString& filePath) {
    ViewportState vp;
    vp.nodes       = mainGridWidget->nodes;
    vp.connections = mainGridWidget->connections;
    vp.zoomFactor  = mainGridWidget->zoomFactor;
    vp.viewOffset  = mainGridWidget->viewOffset;

    auto result = ProjectSerializer::save(filePath, vp);
    if (!result.ok) { QMessageBox::warning(this, "Erreur", result.errorMsg); return; }

    isModified=false; setWindowModified(false);
    showStatusMessage(QString("Enregistré : %1").arg(QFileInfo(filePath).fileName()));
}

void MainWindow::loadFromFile(const QString& filePath) {
    if (!maybeSave()) return;
    while (tabWidget->count()>1) tabWidget->removeTab(1);

    ViewportState vp;
    auto result = ProjectSerializer::load(filePath, vp);
    if (!result.ok) { QMessageBox::warning(this,"Erreur",result.errorMsg); return; }

    mainGridWidget->nodes       = vp.nodes;
    mainGridWidget->connections = vp.connections;
    mainGridWidget->zoomFactor  = vp.zoomFactor;
    mainGridWidget->viewOffset  = vp.viewOffset;
    // Rebuild toutes les LUTs après chargement
    for (Function& f : FunctionRegistry::instance().functions())
        f.rebuildCache();
    mainGridWidget->rebuildLut();
    mainGridWidget->propagateSignals();
    mainGridWidget->update();

    currentFilePath=filePath; isModified=false; setWindowModified(false);
    functionListWidget->refreshFunctionList();
    updateWindowTitle();
    showStatusMessage(QString("Fichier chargé : %1").arg(QFileInfo(filePath).fileName()));
}

void MainWindow::newFile() {
    if (!maybeSave()) return;
    while (tabWidget->count()>1) tabWidget->removeTab(1);
    mainGridWidget->nodes.clear();
    mainGridWidget->connections.clear();
    mainGridWidget->resetView();
    resetBuiltinFunctions();
    currentFilePath.clear(); isModified=false; setWindowModified(false);
    functionListWidget->refreshFunctionList();
    updateWindowTitle();
    showStatusMessage("Nouveau projet créé");
}

bool MainWindow::save() {
    if (currentFilePath.isEmpty()) return saveAs();
    saveToFile(currentFilePath); return true;
}
bool MainWindow::saveAs() {
    QString path = QFileDialog::getSaveFileName(this,"Enregistrer sous","","LogicSim (*.lsim)");
    if (path.isEmpty()) return false;
    if (!path.endsWith(".lsim")) path+=".lsim";
    currentFilePath=path; save(); return true;
}
bool MainWindow::maybeSave() {
    if (!isModified) return true;
    auto res = QMessageBox::question(this,"Modifications non enregistrées",
        "Enregistrer les modifications avant de continuer ?",
        QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel, QMessageBox::Save);
    if (res==QMessageBox::Save)    return save();
    if (res==QMessageBox::Discard) return true;
    return false;
}
void MainWindow::markModified() {
    isModified=true; setWindowModified(true); updateWindowTitle();
}
void MainWindow::updateWindowTitle() {
    QString title = "LynoxEngine";
    if (!currentFilePath.isEmpty()) title += " — " + QFileInfo(currentFilePath).baseName();
    title += "[*]";
    setWindowTitle(title);
}
void MainWindow::closeEvent(QCloseEvent* e) {
    if (maybeSave()) e->accept(); else e->ignore();
}
GridWidget* MainWindow::activeGrid() const {
    return qobject_cast<GridWidget*>(tabWidget->currentWidget());
}