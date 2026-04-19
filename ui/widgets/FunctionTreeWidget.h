#pragma once
#include <QTreeWidget>

class FunctionTreeWidget : public QTreeWidget {
    Q_OBJECT
public:
    explicit FunctionTreeWidget(QWidget* parent = nullptr);
protected:
    void dropEvent(QDropEvent* event) override;
};