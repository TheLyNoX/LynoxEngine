#pragma once

#include <QMainWindow>
#include <QTabWidget>
#include <QTimer>
#include <QLabel>
#include "ui/widgets/GridWidget.h"
#include "ui/widgets/FunctionListWidget.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    void newFile();
    void loadFromFile(const QString& filePath);
    void saveToFile(const QString& filePath);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void buildMenuBar();
    void buildStatusBar();
    void openFunctionTab(const Function& func);
    void openFunctionTab(const QString& name);
    GridWidget* createGridForFunction(int functionId = -1);
    GridWidget* activeGrid() const;

    bool save();
    bool saveAs();
    bool maybeSave();
    void markModified();
    void updateWindowTitle();
    void showStatusMessage(const QString& msg);
    void onTabChanged(int index);
    void toggleClock(bool enabled);
    void exportToImage();
    void showAbout();
    void showSettings();
    void showPluginManager();

    FunctionListWidget* functionListWidget = nullptr;
    QTabWidget*         tabWidget          = nullptr;
    GridWidget*         mainGridWidget     = nullptr;
    QLabel*             statusLabel        = nullptr;
    QTimer*             clockTimer         = nullptr;

    QString currentFilePath;
    bool    isModified = false;

private slots:
    void onNodeDropped(const QString& functionName, const QPointF& pos);
    void editFunction(const Function& func);
    void deleteFunction(int functionId);
    void editFolder(const QString& folderName);
    void deleteFolder(const QString& folderName);
};