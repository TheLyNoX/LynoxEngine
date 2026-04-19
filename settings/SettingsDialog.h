#pragma once

#include <QDialog>
#include <QDoubleSpinBox>
#include <QListWidget>
#include <QSpinBox>
#include <QLineEdit>

class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget* parent = nullptr);

private slots:
    void onAccepted();
    void onAddPinType();
    void onRemovePinType();
    void refreshPinTypeList();

private:
    void buildUi();

    QDoubleSpinBox* m_tickSpin       = nullptr;

    // Section types de pins
    QListWidget*    m_pinTypeList    = nullptr;
    QSpinBox*       m_newBitsSpin    = nullptr;
    QLineEdit*      m_newNameEdit    = nullptr;
};
