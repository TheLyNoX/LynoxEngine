#pragma once

#include <QDialog>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>

// ─────────────────────────────────────────────
//  PluginManagerDialog
//  Shows all registered plugins with checkboxes
//  to enable/disable them.
// ─────────────────────────────────────────────
class PluginManagerDialog : public QDialog {
    Q_OBJECT
public:
    explicit PluginManagerDialog(QWidget* parent = nullptr);

private slots:
    void onItemChanged(QListWidgetItem* item);

private:
    void buildUi();
    void populate();

    QListWidget* m_list  = nullptr;
    QLabel*      m_desc  = nullptr;
};