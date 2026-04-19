#include "SettingsDialog.h"
#include "AppSettings.h"
#include "../core/PinType.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QFrame>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QMessageBox>

SettingsDialog::SettingsDialog(QWidget* parent)
    : QDialog(parent)
{
    buildUi();
}

void SettingsDialog::buildUi() {
    setWindowTitle("Paramètres");
    setMinimumWidth(420);
    setMinimumHeight(520);

    auto* lay = new QVBoxLayout(this);
    lay->setSpacing(14);
    lay->setContentsMargins(20, 20, 20, 20);

    auto* title = new QLabel("⚙️ Paramètres", this);
    title->setStyleSheet("font-size:15px; font-weight:700; color:#e8e8ff;"
                         "text-transform:none; letter-spacing:0;");
    lay->addWidget(title);

    auto* sep = new QFrame(this);
    sep->setFrameShape(QFrame::HLine);
    lay->addWidget(sep);

    // ── Section Horloge ───────────────────────────────────────────────────
    auto* clockLabel = new QLabel("Horloge", this);
    clockLabel->setStyleSheet("font-size:12px; font-weight:600; color:#00bcd4;"
                               "text-transform:none; letter-spacing:0;");
    lay->addWidget(clockLabel);

    auto* form = new QFormLayout;
    form->setSpacing(10);

    m_tickSpin = new QDoubleSpinBox(this);
    m_tickSpin->setRange(0.01, 60.0);
    m_tickSpin->setDecimals(3);
    m_tickSpin->setSingleStep(0.1);
    m_tickSpin->setSuffix(" s");
    m_tickSpin->setToolTip("Durée d'un tick d'horloge en secondes (> 0)");
    m_tickSpin->setValue(AppSettings::instance().clockTickSeconds());

    form->addRow("Durée d'un tick :", m_tickSpin);
    lay->addLayout(form);

    auto* hint = new QLabel(
        "Valeur par défaut : 0.5 s. "
        "Les nœuds CLOCK et DELAY utilisent des multiples de ce tick.",
        this);
    hint->setWordWrap(true);
    hint->setStyleSheet("color:#8888aa; font-size:11px; text-transform:none; font-weight:normal;");
    lay->addWidget(hint);

    // ── Séparateur ────────────────────────────────────────────────────────
    auto* sep2 = new QFrame(this);
    sep2->setFrameShape(QFrame::HLine);
    lay->addWidget(sep2);

    // ── Section Types de pins ─────────────────────────────────────────────
    auto* pinLabel = new QLabel("Types de pins personnalisés", this);
    pinLabel->setStyleSheet("font-size:12px; font-weight:600; color:#00bcd4;"
                             "text-transform:none; letter-spacing:0;");
    lay->addWidget(pinLabel);

    auto* pinHint = new QLabel(
        "Vous pouvez créer des types de bus sur mesure (ex: 3-bit, 12-bit).\n"
        "Les types prédéfinis (1, 8, 16, 32-bit) ne peuvent pas être supprimés.",
        this);
    pinHint->setWordWrap(true);
    pinHint->setStyleSheet("color:#8888aa; font-size:11px; text-transform:none; font-weight:normal;");
    lay->addWidget(pinHint);

    // Liste des types existants
    m_pinTypeList = new QListWidget(this);
    m_pinTypeList->setMaximumHeight(140);
    m_pinTypeList->setStyleSheet(
        "QListWidget { background:#12121a; border:1px solid #333355; border-radius:4px; color:#e8e8ff; }"
        "QListWidget::item:selected { background:#2a2a4a; }");
    lay->addWidget(m_pinTypeList);

    // Bouton supprimer
    auto* removeBtn = new QPushButton("🗑 Supprimer le type sélectionné", this);
    removeBtn->setToolTip("Supprime uniquement les types personnalisés");
    lay->addWidget(removeBtn);

    // ── Formulaire ajout nouveau type ────────────────────────────────────
    auto* addGroup = new QGroupBox("Ajouter un type", this);
    addGroup->setStyleSheet("QGroupBox { color:#aab; font-weight:600; margin-top:8px; }"
                            "QGroupBox::title { subcontrol-origin: margin; left:8px; }");
    auto* addLay = new QFormLayout(addGroup);
    addLay->setSpacing(8);

    m_newBitsSpin = new QSpinBox(this);
    m_newBitsSpin->setRange(1, 64);
    m_newBitsSpin->setValue(3);
    m_newBitsSpin->setToolTip("Nombre de bits du nouveau type (1 à 64)");
    addLay->addRow("Nombre de bits :", m_newBitsSpin);

    m_newNameEdit = new QLineEdit(this);
    m_newNameEdit->setPlaceholderText("ex: 3-bit  (laisser vide = auto)");
    addLay->addRow("Nom :", m_newNameEdit);

    auto* addBtn = new QPushButton("➕ Créer ce type", this);
    addBtn->setObjectName("primaryBtn");
    addLay->addRow("", addBtn);

    lay->addWidget(addGroup);
    lay->addStretch();

    // ── Boutons OK / Annuler ──────────────────────────────────────────────
    auto* btnBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btnBox->button(QDialogButtonBox::Ok)->setObjectName("primaryBtn");
    btnBox->button(QDialogButtonBox::Ok)->setText("Appliquer");
    btnBox->button(QDialogButtonBox::Cancel)->setText("Annuler");
    lay->addWidget(btnBox);

    connect(addBtn,    &QPushButton::clicked, this, &SettingsDialog::onAddPinType);
    connect(removeBtn, &QPushButton::clicked, this, &SettingsDialog::onRemovePinType);
    connect(btnBox, &QDialogButtonBox::accepted, this, &SettingsDialog::onAccepted);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    refreshPinTypeList();
}

// ─────────────────────────────────────────────
//  Rafraîchir la liste des types
// ─────────────────────────────────────────────
void SettingsDialog::refreshPinTypeList() {
    m_pinTypeList->clear();
    for (const PinTypeDef& d : PinTypeRegistry::instance().all()) {
        QString label = QString("%1  (%2 bit%3)%4")
            .arg(d.name)
            .arg(d.bits)
            .arg(d.bits > 1 ? "s" : "")
            .arg(d.builtin ? "  [prédéfini]" : "");
        auto* item = new QListWidgetItem(label, m_pinTypeList);
        // Stocker l'ID dans les données de l'item
        item->setData(Qt::UserRole, static_cast<int>(d.id));
        if (d.builtin)
            item->setForeground(QColor(0x66, 0x66, 0x88));
    }
}

// ─────────────────────────────────────────────
//  Ajouter un type custom
// ─────────────────────────────────────────────
void SettingsDialog::onAddPinType() {
    int bits = m_newBitsSpin->value();
    QString name = m_newNameEdit->text().trimmed();
    if (name.isEmpty())
        name = QString("%1-bit").arg(bits);

    PinType id = AppSettings::instance().addCustomPinType(bits, name);
    if (id < PinTypeId::CustomBase) {
        QMessageBox::warning(this, "Erreur",
            "Impossible de créer ce type (nom déjà existant ou trop de types custom).");
        return;
    }
    m_newNameEdit->clear();
    refreshPinTypeList();
}

// ─────────────────────────────────────────────
//  Supprimer un type custom
// ─────────────────────────────────────────────
void SettingsDialog::onRemovePinType() {
    auto* item = m_pinTypeList->currentItem();
    if (!item) return;

    PinType id = static_cast<PinType>(item->data(Qt::UserRole).toInt());
    const PinTypeDef* def = PinTypeRegistry::instance().find(id);
    if (!def) return;

    if (def->builtin) {
        QMessageBox::information(this, "Type prédéfini",
            "Les types prédéfinis (1, 8, 16, 32-bit) ne peuvent pas être supprimés.");
        return;
    }

    auto res = QMessageBox::question(this, "Confirmer",
        QString("Supprimer le type \"%1\" ?\n\n"
                "Les pins déjà configurés avec ce type ne seront plus connus "
                "et afficheront \"?-bit\".").arg(def->name));
    if (res != QMessageBox::Yes) return;

    AppSettings::instance().removeCustomPinType(id);
    refreshPinTypeList();
}

// ─────────────────────────────────────────────
//  Appliquer
// ─────────────────────────────────────────────
void SettingsDialog::onAccepted() {
    double val = m_tickSpin->value();
    if (val <= 0.0) val = 0.5;
    AppSettings::instance().setClockTickSeconds(val);
    AppSettings::instance().save();
    accept();
}
