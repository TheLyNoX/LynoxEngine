#include "FunctionTreeWidget.h"
#include "FunctionListWidget.h"
#include <QDropEvent>

FunctionTreeWidget::FunctionTreeWidget(QWidget* parent)
    : QTreeWidget(parent)
{
    setAcceptDrops(true);
    setDragEnabled(true);
    setDragDropMode(QAbstractItemView::InternalMove);
    setDefaultDropAction(Qt::MoveAction);
}

static void swapItems(QTreeWidget* tree, QTreeWidgetItem* a, QTreeWidgetItem* b) {
    if (!a || !b || a==b) return;
    QTreeWidgetItem* pa=a->parent(), *pb=b->parent();
    int ia=pa?pa->indexOfChild(a):tree->indexOfTopLevelItem(a);
    int ib=pb?pb->indexOfChild(b):tree->indexOfTopLevelItem(b);
    bool same=(pa==pb);
    if (same && ia>ib) { std::swap(a,b); std::swap(ia,ib); }
    if (pa) pa->takeChild(ia); else tree->takeTopLevelItem(ia);
    if (same) ib--;
    if (pb) pb->takeChild(ib); else tree->takeTopLevelItem(ib);
    if (pa) pa->insertChild(ia,b); else tree->insertTopLevelItem(ia,b);
    if (pb) pb->insertChild(ib,a); else tree->insertTopLevelItem(ib,a);
}

void FunctionTreeWidget::dropEvent(QDropEvent* e) {
    QTreeWidgetItem* src=currentItem();
    if (!src) { e->ignore(); return; }
    QTreeWidgetItem* tgt=itemAt(e->position().toPoint());
    if (!tgt||tgt==src) { e->ignore(); return; }
    if (tgt->data(0,Qt::UserRole+1).toString()!="folder") {
        swapItems(this,src,tgt);
        if (auto* lw=qobject_cast<FunctionListWidget*>(parentWidget())) lw->updateParentAndIndex();
        e->ignore(); return;
    }
    QTreeWidget::dropEvent(e);
    if (auto* lw=qobject_cast<FunctionListWidget*>(parentWidget())) lw->updateParentAndIndex();
}