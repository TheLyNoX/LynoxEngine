#include "PinType.h"
#include <QSettings>
#include <algorithm>

// ─────────────────────────────────────────────
//  Singleton
// ─────────────────────────────────────────────
PinTypeRegistry& PinTypeRegistry::instance() {
    static PinTypeRegistry reg;
    return reg;
}

PinTypeRegistry::PinTypeRegistry() {
    initBuiltins();
    load();
}

// ─────────────────────────────────────────────
//  Built-ins (IDs 0-3, immuables)
// ─────────────────────────────────────────────
void PinTypeRegistry::initBuiltins() {
    m_types.clear();

    auto add = [&](PinType id, int bits, const QString& name,
                   const QColor& on, const QColor& off) {
        PinTypeDef d;
        d.id       = id;
        d.bits     = bits;
        d.name     = name;
        d.colorOn  = on;
        d.colorOff = off;
        d.builtin  = true;
        m_types.append(d);
    };

    add(PinTypeId::Bit1,  1,  "1-bit",  QColor(0x00,0xe6,0x76), QColor(0x44,0x44,0x66));
    add(PinTypeId::Bit8,  8,  "8-bit",  QColor(0x29,0xb6,0xf6), QColor(0x1a,0x3a,0x52));
    add(PinTypeId::Bit16, 16, "16-bit", QColor(0xff,0xb3,0x00), QColor(0x4a,0x36,0x00));
    add(PinTypeId::Bit32, 32, "32-bit", QColor(0xff,0x55,0x88), QColor(0x4a,0x18,0x28));
}

// ─────────────────────────────────────────────
//  Lookup
// ─────────────────────────────────────────────
const PinTypeDef* PinTypeRegistry::find(PinType id) const {
    for (const auto& d : m_types)
        if (d.id == id) return &d;
    return nullptr;
}

PinTypeDef* PinTypeRegistry::find(PinType id) {
    for (auto& d : m_types)
        if (d.id == id) return &d;
    return nullptr;
}

// ─────────────────────────────────────────────
//  Commodity accessors (fallback to Bit1 if unknown)
// ─────────────────────────────────────────────
int PinTypeRegistry::bitWidth(PinType t) const {
    if (const auto* d = find(t)) return d->bits;
    return 1;
}

QString PinTypeRegistry::typeName(PinType t) const {
    if (const auto* d = find(t)) return d->name;
    return QString("?-bit");
}

QColor PinTypeRegistry::typeColorOn(PinType t) const {
    if (const auto* d = find(t)) return d->colorOn;
    return QColor(0x00,0xe6,0x76);
}

QColor PinTypeRegistry::typeColorOff(PinType t) const {
    if (const auto* d = find(t)) return d->colorOff;
    return QColor(0x44,0x44,0x66);
}

quint32 PinTypeRegistry::valueMask(PinType t) const {
    int b = bitWidth(t);
    if (b >= 32) return 0xFFFFFFFF;
    return (1u << b) - 1u;
}

// ─────────────────────────────────────────────
//  Prochain ID custom disponible (>= 128)
// ─────────────────────────────────────────────
PinType PinTypeRegistry::nextCustomId() const {
    PinType maxId = PinTypeId::CustomBase - 1;
    for (const auto& d : m_types)
        if (!d.builtin && d.id > maxId) maxId = d.id;
    // Saturation à 255
    return (maxId < 255) ? (maxId + 1) : PinTypeId::CustomBase;
}

// ─────────────────────────────────────────────
//  Ajouter un type custom
// ─────────────────────────────────────────────
PinType PinTypeRegistry::addCustomType(int bits, const QString& name,
                                       const QColor& colorOn,
                                       const QColor& colorOff) {
    if (bits <= 0 || bits > 64 || name.trimmed().isEmpty())
        return PinTypeId::Bit1;

    // Vérifier l'unicité du nom
    for (const auto& d : m_types)
        if (d.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0)
            return d.id;  // déjà existant → retourner son ID

    PinType newId = nextCustomId();
    if (newId < PinTypeId::CustomBase) return PinTypeId::Bit1; // overflow

    PinTypeDef d;
    d.id       = newId;
    d.bits     = bits;
    d.name     = name.trimmed();
    d.colorOn  = colorOn;
    d.colorOff = colorOff;
    d.builtin  = false;
    m_types.append(d);

    save();
    return newId;
}

// ─────────────────────────────────────────────
//  Supprimer un type custom
// ─────────────────────────────────────────────
bool PinTypeRegistry::removeCustomType(PinType id) {
    for (int i = 0; i < m_types.size(); ++i) {
        if (m_types[i].id == id) {
            if (m_types[i].builtin) return false;  // immuable
            m_types.removeAt(i);
            save();
            return true;
        }
    }
    return false;
}

// ─────────────────────────────────────────────
//  Persistance  (QSettings group "pinTypes")
// ─────────────────────────────────────────────
void PinTypeRegistry::save() const {
    QSettings s;
    s.beginWriteArray("pinTypes");
    int idx = 0;
    for (const auto& d : m_types) {
        if (d.builtin) continue;
        s.setArrayIndex(idx++);
        s.setValue("id",       static_cast<int>(d.id));
        s.setValue("bits",     d.bits);
        s.setValue("name",     d.name);
        s.setValue("colorOn",  d.colorOn.name(QColor::HexArgb));
        s.setValue("colorOff", d.colorOff.name(QColor::HexArgb));
    }
    s.endArray();
}

void PinTypeRegistry::load() {
    // Retirer les anciens types custom
    m_types.erase(
        std::remove_if(m_types.begin(), m_types.end(),
                       [](const PinTypeDef& d){ return !d.builtin; }),
        m_types.end());

    QSettings s;
    int count = s.beginReadArray("pinTypes");
    for (int i = 0; i < count; ++i) {
        s.setArrayIndex(i);
        PinTypeDef d;
        d.id       = static_cast<PinType>(s.value("id", PinTypeId::CustomBase).toInt());
        d.bits     = s.value("bits", 1).toInt();
        d.name     = s.value("name", "custom").toString();
        d.colorOn  = QColor(s.value("colorOn",  "#ffaa00").toString());
        d.colorOff = QColor(s.value("colorOff", "#443300").toString());
        d.builtin  = false;

        if (d.id >= PinTypeId::CustomBase && d.bits > 0 && !d.name.isEmpty())
            m_types.append(d);
    }
    s.endArray();
}
