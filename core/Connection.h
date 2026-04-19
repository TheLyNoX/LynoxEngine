#pragma once
#include <QDataStream>
#include "PinType.h"

struct Connection {
    int     fromNodeId      = -1;
    int     fromOutputIndex = 0;
    int     toNodeId        = -1;
    int     toInputIndex    = 0;
    bool    active          = false;

    // Type du bus transporté (quint8 = PinType)
    PinType pinType         = PinTypeId::Bit1;

    // Valeur numérique transmise (pour affichage sur les bus > 1 bit)
    quint32 busValue        = 0;

    bool isValid() const { return fromNodeId >= 0 && toNodeId >= 0; }
};

inline QDataStream& operator<<(QDataStream& out, const Connection& c) {
    out << c.fromNodeId << c.fromOutputIndex
        << c.toNodeId   << c.toInputIndex
        << c.active
        << static_cast<quint8>(c.pinType)
        << c.busValue;
    return out;
}

inline QDataStream& operator>>(QDataStream& in, Connection& c) {
    quint8 pt = 0;
    in >> c.fromNodeId >> c.fromOutputIndex
       >> c.toNodeId   >> c.toInputIndex
       >> c.active
       >> pt
       >> c.busValue;
    c.pinType = pt;
    return in;
}
