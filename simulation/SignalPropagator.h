#pragma once

#include <QVector>
#include "../core/Node.h"
#include "../core/Connection.h"
#include "LutCache.h"

// ─────────────────────────────────────────────
//  SignalPropagator  (Single Responsibility)
//
//  Handles all signal propagation logic for a
//  collection of nodes and connections.
//  Utilise LutCache pour les îlots combinatoires.
// ─────────────────────────────────────────────
class SignalPropagator {
public:
    // Propagate signals. Uses lut if valid, else iterative fallback.
    static bool propagate(QVector<Node>& nodes,
                          QVector<Connection>& connections,
                          int maxIterations = 100,
                          LutCache* lut = nullptr);

    // Advance one clock tick for CLOCK and DELAY nodes.
    static bool tickClock(QVector<Node>& nodes,
                          QVector<Connection>& connections,
                          LutCache* lut = nullptr);
};