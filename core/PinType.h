#pragma once

#include <QColor>
#include <QString>
#include <QVector>
#include <QDataStream>

// ─────────────────────────────────────────────
//  PinType  –  identifiant numérique d'un type de pin/connexion
//
//  Les types prédéfinis sont réservés en dessous de 128.
//  Les types personnalisés (créés via les préférences) utilisent
//  des IDs >= 128, persistés dans QSettings par PinTypeRegistry.
//
//  PinType est maintenant un simple quint8 ; toutes les métadonnées
//  (nom, bits, couleur) sont stockées dans PinTypeRegistry.
// ─────────────────────────────────────────────

using PinType = quint8;

// IDs prédéfinis (ne pas modifier ces valeurs — elles sont
// sérialisées dans les fichiers .lsim)
namespace PinTypeId {
    constexpr PinType Bit1  = 0;
    constexpr PinType Bit8  = 1;
    constexpr PinType Bit16 = 2;
    constexpr PinType Bit32 = 3;
    constexpr PinType CustomBase = 128;  // IDs custom >= 128
}

// ─────────────────────────────────────────────
//  PinTypeDef  –  définition d'un type de pin
// ─────────────────────────────────────────────
struct PinTypeDef {
    PinType id      = PinTypeId::Bit1;
    int     bits    = 1;
    QString name;        // ex: "3-bit", "12-bit"
    QColor  colorOn;     // couleur active
    QColor  colorOff;    // couleur inactive
    bool    builtin = false;  // true = prédéfini, false = utilisateur

    bool isValid() const { return bits > 0 && !name.isEmpty(); }
};

// ─────────────────────────────────────────────
//  PinTypeRegistry  –  singleton gérant tous les types
// ─────────────────────────────────────────────
class PinTypeRegistry {
public:
    static PinTypeRegistry& instance();

    // Accès
    const QVector<PinTypeDef>& all() const { return m_types; }
    const PinTypeDef* find(PinType id) const;
    PinTypeDef*       find(PinType id);

    // Types custom : ajouter / supprimer
    // Retourne l'ID assigné, ou PinTypeId::Bit1 en cas d'erreur
    PinType addCustomType(int bits, const QString& name,
                          const QColor& colorOn  = QColor(0xff,0xaa,0x00),
                          const QColor& colorOff = QColor(0x44,0x33,0x00));
    bool    removeCustomType(PinType id);  // false si builtin ou inexistant

    // Persistance (appelé par AppSettings)
    void save() const;
    void load();

    // Commodités
    int     bitWidth(PinType t) const;
    QString typeName(PinType t) const;
    QColor  typeColorOn (PinType t) const;
    QColor  typeColorOff(PinType t) const;
    quint32 valueMask(PinType t) const;

private:
    PinTypeRegistry();
    void initBuiltins();
    PinType nextCustomId() const;

    QVector<PinTypeDef> m_types;
};

// ─────────────────────────────────────────────
//  Fonctions utilitaires (compat avec l'ancien code)
// ─────────────────────────────────────────────
inline int pinBitWidth(PinType t) {
    return PinTypeRegistry::instance().bitWidth(t);
}

inline QString pinTypeName(PinType t) {
    return PinTypeRegistry::instance().typeName(t);
}

inline QColor pinTypeColor(PinType t, bool active) {
    auto& reg = PinTypeRegistry::instance();
    return active ? reg.typeColorOn(t) : reg.typeColorOff(t);
}
