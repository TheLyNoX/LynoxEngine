#pragma once

#include <QWidget>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QPushButton>
#include <QLineEdit>
#include "../../core/Function.h"

class FunctionTreeWidget;

class FunctionListWidget : public QWidget {
    Q_OBJECT
public:
    explicit FunctionListWidget(QWidget* parent = nullptr);

    void refreshFunctionList();
    void updateParentAndIndex();

    QTreeWidget* treeWidget = nullptr;

signals:
    void functionSelected(Function func);
    void requestEditFunction(const Function&);
    void requestDeleteFunction(int functionId);
    void requestEditFolder(const QString& folderName);
    void requestDeleteFolder(const QString& folderName);
    void functionDoubleClicked(const QString& functionName);

private slots:
    void onItemClicked(QTreeWidgetItem* item, int col);
    void onAddFunction();
    void onAddFolder();
    void onContextMenu(const QPoint& pos);
    void onSearchChanged(const QString& text);
};