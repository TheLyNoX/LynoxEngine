#pragma once

#include <QDialog>
#include <QComboBox>
#include <QColor>
#include <QVector>
#include "../../core/Function.h"
#include "../../core/PinType.h"

class QLineEdit;
class QSpinBox;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

class FunctionEditDialog : public QDialog {
    Q_OBJECT
public:
    explicit FunctionEditDialog(QWidget* parent = nullptr);
    explicit FunctionEditDialog(const Function& func, QWidget* parent = nullptr);

    void     setFunction(const Function& func);
    QString  getName() const;
    bool     isNameValid(const QString& name,
                         const std::vector<Function>& list, int editingId) const;
    Function getFunction() const;

private slots:
    void chooseColor();
    void updatePreview();
    void rebuildPinTypeRows();

private:
    void buildUi();

    QLineEdit*    nameEdit      = nullptr;
    QSpinBox*     inputSpin     = nullptr;
    QSpinBox*     outputSpin    = nullptr;
    QPushButton*  colorButton   = nullptr;
    QWidget*      previewWidget = nullptr;

    // Listes des combos pour les types de pins
    QScrollArea*  pinTypeScroll  = nullptr;
    QWidget*      pinTypeWidget  = nullptr;
    QVBoxLayout*  pinTypeLayout  = nullptr;

    QVector<QComboBox*> inputTypeCombo;
    QVector<QComboBox*> outputTypeCombo;
    // Pin names (for INPUT/OUTPUT display in parent)
    QVector<QString> inputPinNames;
    QVector<QString> outputPinNames;

    QColor currentColor = QColor(0x2a, 0x6e, 0x9e);
    int    editingId    = -1;

    void movePinUp(bool isInput, int index);
    void movePinDown(bool isInput, int index);
};
