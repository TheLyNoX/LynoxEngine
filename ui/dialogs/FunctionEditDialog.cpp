#include "FunctionEditDialog.h"
#include "../../Theme.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QColorDialog>
#include <QPainter>
#include <QFrame>
#include <QScrollArea>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <algorithm>

// ─────────────────────────────────────────────
//  Helpers
// ─────────────────────────────────────────────
static QComboBox* makePinTypeCombo(QWidget* parent, PinType def = PinTypeId::Bit1) {
    auto* cb = new QComboBox(parent);
    // Remplir depuis le registre dynamique (inclut les types custom)
    const auto& all = PinTypeRegistry::instance().all();
    int selIdx = 0;
    for (int i = 0; i < all.size(); ++i) {
        const PinTypeDef& d = all[i];
        cb->addItem(QString("%1  (%2-bit)").arg(d.name).arg(d.bits),
                    static_cast<int>(d.id));
        if (d.id == def) selIdx = i;
    }
    cb->setCurrentIndex(selIdx);
    return cb;
}

// ─────────────────────────────────────────────
//  Mini preview widget
// ─────────────────────────────────────────────
class NodePreview : public QWidget {
public:
    QString          label;
    QColor           color  = QColor(0x2a, 0x6e, 0x9e);
    int              numIn  = 1;
    int              numOut = 1;
    QVector<PinType> inTypes;
    QVector<PinType> outTypes;

    explicit NodePreview(QWidget* p=nullptr) : QWidget(p) { setMinimumSize(200, 100); }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor(0x12,0x12,0x1a));
        int rows = std::max(numIn, numOut);
        int rowH = std::max(20, std::min((rect().height()-20) / std::max(rows,1), 36));
        int h    = rows * rowH;
        int w    = rect().width() / 2;
        int x0   = (rect().width() - w) / 2;
        int y0   = (rect().height() - h) / 2;
        QRect body(x0, y0, w, h);
        QLinearGradient grad(body.topLeft(), body.bottomLeft());
        grad.setColorAt(0, color.lighter(140)); grad.setColorAt(1, color);
        p.setBrush(grad); p.setPen(QPen(QColor(0x00,0xbc,0xd4), 1.5));
        p.drawRoundedRect(body, 5, 5);
        p.setPen(QColor(0xe8,0xe8,0xff));
        QFont f = p.font(); f.setBold(true); f.setPointSize(9); p.setFont(f);
        p.drawText(body, Qt::AlignCenter, label.isEmpty() ? "?" : label);
        QFont sf = p.font(); sf.setPointSize(6); sf.setBold(false); p.setFont(sf);
        for (int i = 0; i < numIn; ++i) {
            int py = y0 + i * rowH + rowH / 2;
            PinType pt = (i < inTypes.size()) ? inTypes[i] : PinTypeId::Bit1;
            QColor col = pinTypeColor(pt, false);
            p.setPen(QPen(col, 1.5)); p.drawLine(x0-14, py, x0, py);
            p.setBrush(col); p.setPen(Qt::NoPen);
            p.drawEllipse(QPoint(x0-14, py), 4, 4);
            if (pt != PinTypeId::Bit1) {
                p.setPen(col.lighter(130));
                p.drawText(QRect(x0-14+8, py-7, 36, 14), Qt::AlignLeft|Qt::AlignVCenter, pinTypeName(pt));
            }
        }
        for (int i = 0; i < numOut; ++i) {
            int py = y0 + i * rowH + rowH / 2;
            PinType pt = (i < outTypes.size()) ? outTypes[i] : PinTypeId::Bit1;
            QColor col = pinTypeColor(pt, false);
            p.setPen(QPen(col, 1.5)); p.drawLine(x0+w, py, x0+w+14, py);
            p.setBrush(col); p.setPen(Qt::NoPen);
            p.drawEllipse(QPoint(x0+w+14, py), 4, 4);
        }
    }
};

// ─────────────────────────────────────────────
//  Constructors
// ─────────────────────────────────────────────
FunctionEditDialog::FunctionEditDialog(QWidget* parent) : QDialog(parent) { buildUi(); }
FunctionEditDialog::FunctionEditDialog(const Function& func, QWidget* parent)
    : FunctionEditDialog(parent) { setFunction(func); }

void FunctionEditDialog::buildUi() {
    setWindowTitle("Créer / Modifier une porte logique");
    setMinimumWidth(480);
    setMinimumHeight(500);

    auto* lay = new QVBoxLayout(this);
    lay->setSpacing(12); lay->setContentsMargins(20, 20, 20, 20);

    auto* title = new QLabel("Configurer la porte", this);
    title->setStyleSheet("font-size:15px;font-weight:700;color:#e8e8ff;");
    lay->addWidget(title);

    auto* sep = new QFrame(this); sep->setFrameShape(QFrame::HLine); lay->addWidget(sep);

    // ── Champs principaux ──────────────────────────────────────────────────
    auto* form = new QFormLayout; form->setSpacing(10); form->setLabelAlignment(Qt::AlignRight);

    nameEdit = new QLineEdit(this); nameEdit->setPlaceholderText("ex: HALF_ADDER");
    form->addRow("Nom :", nameEdit);

    inputSpin = new QSpinBox(this); inputSpin->setRange(0, 128); inputSpin->setValue(1);
    form->addRow("Entrées :", inputSpin);

    outputSpin = new QSpinBox(this); outputSpin->setRange(1, 128); outputSpin->setValue(1);
    form->addRow("Sorties :", outputSpin);

    colorButton = new QPushButton("Choisir la couleur", this);
    colorButton->setStyleSheet(
        QString("background-color:%1;color:white;font-weight:600;").arg(currentColor.name()));
    form->addRow("Couleur :", colorButton);
    lay->addLayout(form);

    // ── Types des pins ─────────────────────────────────────────────────────
    auto* pinGroup = new QGroupBox("Types des pins", this);
    pinGroup->setStyleSheet("QGroupBox { color:#aab; font-weight:600; margin-top:8px; }"
                            "QGroupBox::title { subcontrol-origin: margin; left:8px; }");
    auto* pinGroupLayout = new QVBoxLayout(pinGroup);
    pinGroupLayout->setContentsMargins(8, 14, 8, 8);

    pinTypeScroll = new QScrollArea(this);
    pinTypeScroll->setWidgetResizable(true);
    pinTypeScroll->setMaximumHeight(180);
    pinTypeScroll->setStyleSheet("QScrollArea { border: none; background: transparent; }");

    pinTypeWidget  = new QWidget(pinTypeScroll);
    pinTypeLayout  = new QVBoxLayout(pinTypeWidget);
    pinTypeLayout->setSpacing(4); pinTypeLayout->setContentsMargins(0,0,0,0);

    pinTypeScroll->setWidget(pinTypeWidget);
    pinGroupLayout->addWidget(pinTypeScroll);
    lay->addWidget(pinGroup);

    // ── Preview ────────────────────────────────────────────────────────────
    lay->addWidget(new QLabel("Aperçu", this));
    auto* preview = new NodePreview(this);
    preview->setMinimumHeight(120);
    previewWidget = preview;
    lay->addWidget(preview);

    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btnBox->button(QDialogButtonBox::Ok)->setObjectName("primaryBtn");
    btnBox->button(QDialogButtonBox::Ok)->setText("Confirmer");
    btnBox->button(QDialogButtonBox::Cancel)->setText("Annuler");
    lay->addWidget(btnBox);

    connect(colorButton, &QPushButton::clicked, this, &FunctionEditDialog::chooseColor);
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(nameEdit,   &QLineEdit::textChanged,           this, &FunctionEditDialog::updatePreview);
    connect(inputSpin,  QOverload<int>::of(&QSpinBox::valueChanged), this, &FunctionEditDialog::rebuildPinTypeRows);
    connect(outputSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &FunctionEditDialog::rebuildPinTypeRows);

    rebuildPinTypeRows();
    updatePreview();
}

// ─────────────────────────────────────────────
//  Rebuild pin-type combo rows
// ─────────────────────────────────────────────
void FunctionEditDialog::rebuildPinTypeRows() {
    int nIn  = inputSpin  ? inputSpin->value()  : 0;
    int nOut = outputSpin ? outputSpin->value() : 1;

    // Save existing types + names before clearing
    QVector<PinType> prevIn, prevOut;
    for (auto* cb : inputTypeCombo)
        prevIn.append(static_cast<quint8>(cb->currentData().toInt()));
    for (auto* cb : outputTypeCombo)
        prevOut.append(static_cast<quint8>(cb->currentData().toInt()));
    // Grow/shrink name lists
    while (inputPinNames.size() < nIn)  inputPinNames.append(QString("In %1").arg(inputPinNames.size()));
    while (outputPinNames.size() < nOut) outputPinNames.append(QString("Out %1").arg(outputPinNames.size()));

    while (QLayoutItem* it = pinTypeLayout->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    inputTypeCombo.clear();
    outputTypeCombo.clear();

    // ── Entrées ────────────────────────────────────────────────
    if (nIn > 0) {
        auto* hdr = new QLabel("  Entrées :", pinTypeWidget);
        hdr->setStyleSheet("color:#88aacc; font-size:11px;");
        pinTypeLayout->addWidget(hdr);

        for (int i = 0; i < nIn; ++i) {
            auto* row = new QWidget(pinTypeWidget);
            auto* hl  = new QHBoxLayout(row);
            hl->setContentsMargins(4, 0, 4, 0); hl->setSpacing(6);

            // Name field
            auto* nameEdit = new QLineEdit(row);
            nameEdit->setPlaceholderText(QString("In %1").arg(i));
            nameEdit->setText(i < inputPinNames.size() ? inputPinNames[i] : "");
            nameEdit->setMaximumWidth(80);
            int captI = i;
            connect(nameEdit, &QLineEdit::textChanged, this, [this, captI](const QString& t){
                if (captI < inputPinNames.size()) inputPinNames[captI] = t;
            });

            PinType def = (i < prevIn.size()) ? prevIn[i] : PinTypeId::Bit1;
            auto* cb    = makePinTypeCombo(row, def);
            connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this, &FunctionEditDialog::updatePreview);

            // Up / Down buttons
            auto* upBtn  = new QPushButton("↑", row); upBtn->setFixedWidth(22);
            auto* dnBtn  = new QPushButton("↓", row); dnBtn->setFixedWidth(22);
            upBtn->setEnabled(i > 0);
            dnBtn->setEnabled(i < nIn - 1);
            connect(upBtn, &QPushButton::clicked, this, [this, captI]{ movePinUp(true, captI); });
            connect(dnBtn, &QPushButton::clicked, this, [this, captI]{ movePinDown(true, captI); });

            hl->addWidget(nameEdit); hl->addWidget(cb); hl->addWidget(upBtn); hl->addWidget(dnBtn);
            inputTypeCombo.append(cb);
            pinTypeLayout->addWidget(row);
        }
    }

    // ── Sorties ────────────────────────────────────────────────
    if (nOut > 0) {
        auto* hdr = new QLabel("  Sorties :", pinTypeWidget);
        hdr->setStyleSheet("color:#88ccaa; font-size:11px; margin-top:4px;");
        pinTypeLayout->addWidget(hdr);

        for (int i = 0; i < nOut; ++i) {
            auto* row = new QWidget(pinTypeWidget);
            auto* hl  = new QHBoxLayout(row);
            hl->setContentsMargins(4, 0, 4, 0); hl->setSpacing(6);

            auto* nameEdit = new QLineEdit(row);
            nameEdit->setPlaceholderText(QString("Out %1").arg(i));
            nameEdit->setText(i < outputPinNames.size() ? outputPinNames[i] : "");
            nameEdit->setMaximumWidth(80);
            int captI = i;
            connect(nameEdit, &QLineEdit::textChanged, this, [this, captI](const QString& t){
                if (captI < outputPinNames.size()) outputPinNames[captI] = t;
            });

            PinType def = (i < prevOut.size()) ? prevOut[i] : PinTypeId::Bit1;
            auto* cb    = makePinTypeCombo(row, def);
            connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this, &FunctionEditDialog::updatePreview);

            auto* upBtn = new QPushButton("↑", row); upBtn->setFixedWidth(22);
            auto* dnBtn = new QPushButton("↓", row); dnBtn->setFixedWidth(22);
            upBtn->setEnabled(i > 0);
            dnBtn->setEnabled(i < nOut - 1);
            connect(upBtn, &QPushButton::clicked, this, [this, captI]{ movePinUp(false, captI); });
            connect(dnBtn, &QPushButton::clicked, this, [this, captI]{ movePinDown(false, captI); });

            hl->addWidget(nameEdit); hl->addWidget(cb); hl->addWidget(upBtn); hl->addWidget(dnBtn);
            outputTypeCombo.append(cb);
            pinTypeLayout->addWidget(row);
        }
    }

    pinTypeLayout->addStretch();
    updatePreview();
}

void FunctionEditDialog::movePinUp(bool isInput, int index) {
    auto& names  = isInput ? inputPinNames  : outputPinNames;
    auto& combos = isInput ? inputTypeCombo : outputTypeCombo;
    if (index <= 0 || index >= combos.size()) return;
    names.swapItemsAt(index - 1, index);
    // swap combo data (save types, rebuild)
    QVector<PinType> types;
    for (auto* cb : combos) types.append(static_cast<quint8>(cb->currentData().toInt()));
    std::swap(types[index - 1], types[index]);
    if (isInput)
        for (int i = 0; i < types.size() && i < inputTypeCombo.size(); ++i)
            inputTypeCombo[i]->setCurrentIndex(inputTypeCombo[i]->findData((int)types[i]));
    else
        for (int i = 0; i < types.size() && i < outputTypeCombo.size(); ++i)
            outputTypeCombo[i]->setCurrentIndex(outputTypeCombo[i]->findData((int)types[i]));
    rebuildPinTypeRows();
}

void FunctionEditDialog::movePinDown(bool isInput, int index) {
    auto& combos = isInput ? inputTypeCombo : outputTypeCombo;
    if (index < 0 || index >= combos.size() - 1) return;
    movePinUp(isInput, index + 1);
}

// ─────────────────────────────────────────────
//  Color picker
// ─────────────────────────────────────────────
void FunctionEditDialog::chooseColor() {
    QColor c = QColorDialog::getColor(currentColor, this, "Couleur de la porte");
    if (c.isValid()) {
        currentColor = c;
        colorButton->setStyleSheet(
            QString("background-color:%1;color:%2;font-weight:600;")
            .arg(c.name()).arg(c.lightness() > 128 ? "#000" : "#fff"));
        updatePreview();
    }
}

// ─────────────────────────────────────────────
//  Update preview
// ─────────────────────────────────────────────
void FunctionEditDialog::updatePreview() {
    auto* pv = static_cast<NodePreview*>(previewWidget);
    if (!pv) return;
    pv->label  = nameEdit  ? nameEdit->text() : "";
    pv->color  = currentColor;
    pv->numIn  = inputSpin  ? inputSpin->value()  : 0;
    pv->numOut = outputSpin ? outputSpin->value() : 1;

    pv->inTypes.clear();
    for (auto* cb : inputTypeCombo)
        pv->inTypes.append(static_cast<quint8>(cb->currentData().toInt()));
    pv->outTypes.clear();
    for (auto* cb : outputTypeCombo)
        pv->outTypes.append(static_cast<quint8>(cb->currentData().toInt()));

    pv->update();
}

// ─────────────────────────────────────────────
//  setFunction (pré-remplissage pour édition)
// ─────────────────────────────────────────────
void FunctionEditDialog::setFunction(const Function& func) {
    editingId = func.functionId;
    if (nameEdit)   nameEdit->setText(func.name);
    if (inputSpin)  inputSpin->setValue(func.numInputs);
    if (outputSpin) outputSpin->setValue(func.numOutputs);
    currentColor = func.color;
    if (colorButton)
        colorButton->setStyleSheet(
            QString("background-color:%1;color:%2;font-weight:600;")
            .arg(currentColor.name())
            .arg(currentColor.lightness() > 128 ? "#000" : "#fff"));

    // Reconstruire les combos puis restaurer les types
    rebuildPinTypeRows();
    for (int i = 0; i < func.inputPinTypes.size() && i < inputTypeCombo.size(); ++i)
        inputTypeCombo[i]->setCurrentIndex(static_cast<int>(func.inputPinTypes[i]));
    for (int i = 0; i < func.outputPinTypes.size() && i < outputTypeCombo.size(); ++i)
        outputTypeCombo[i]->setCurrentIndex(static_cast<int>(func.outputPinTypes[i]));

    // Restaurer les noms des pins
    for (int i = 0; i < func.inputPinNames.size() && i < inputPinNames.size(); ++i)
        inputPinNames[i] = func.inputPinNames[i];
    for (int i = 0; i < func.outputPinNames.size() && i < outputPinNames.size(); ++i)
        outputPinNames[i] = func.outputPinNames[i];
    // Repousser les noms dans les champs de texte du layout
    rebuildPinTypeRows();

    updatePreview();
}

QString FunctionEditDialog::getName() const {
    return nameEdit ? nameEdit->text() : QString{};
}

bool FunctionEditDialog::isNameValid(const QString& name,
                                     const std::vector<Function>& list, int eid) const {
    if (name.trimmed().isEmpty()) return false;
    for (const Function& f : list)
        if (f.functionId != eid && f.name.compare(name, Qt::CaseInsensitive) == 0)
            return false;
    return true;
}

Function FunctionEditDialog::getFunction() const {
    Function f(editingId,
               nameEdit  ? nameEdit->text() : "",
               currentColor,
               inputSpin  ? inputSpin->value()  : 1,
               outputSpin ? outputSpin->value() : 1);

    // Copier les types de pins choisis
    f.inputPinTypes.resize(f.numInputs, PinTypeId::Bit1);
    for (int i = 0; i < inputTypeCombo.size() && i < f.numInputs; ++i)
        f.inputPinTypes[i] = static_cast<quint8>(inputTypeCombo[i]->currentData().toInt());

    f.outputPinTypes.resize(f.numOutputs, PinTypeId::Bit1);
    for (int i = 0; i < outputTypeCombo.size() && i < f.numOutputs; ++i)
        f.outputPinTypes[i] = static_cast<quint8>(outputTypeCombo[i]->currentData().toInt());

    // Copier les noms des pins
    f.inputPinNames.resize(f.numInputs);
    for (int i = 0; i < f.numInputs; ++i)
        f.inputPinNames[i] = (i < inputPinNames.size() && !inputPinNames[i].isEmpty())
                             ? inputPinNames[i] : QString("In %1").arg(i);

    f.outputPinNames.resize(f.numOutputs);
    for (int i = 0; i < f.numOutputs; ++i)
        f.outputPinNames[i] = (i < outputPinNames.size() && !outputPinNames[i].isEmpty())
                              ? outputPinNames[i] : QString("Out %1").arg(i);

    f.syncInternalNodePinTypes();
    return f;
}
