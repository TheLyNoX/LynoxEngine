#pragma once

#include <QColor>
#include <QVector>
#include <QPointF>
#include <QString>
#include <QDataStream>
#include "Node.h"
#include "Connection.h"
#include "PinType.h"
#include "../simulation/LutCache.h"

// ─────────────────────────────────────────────
//  Folder
// ─────────────────────────────────────────────
struct Folder {
    QString name;
    QString parentFolder = "";
    int     index       = 0;
    QString description = "";
};

// ─────────────────────────────────────────────
//  Function
// ─────────────────────────────────────────────
struct Function {
    int     functionId = 0;
    QString name;
    QString folderName;
    QColor  color      = Qt::darkCyan;
    int     numInputs  = 0;
    int     numOutputs = 0;
    int     index      = 0;

    QVector<bool>       inputSignals;
    QVector<bool>       outputSignals;
    QVector<Node>       nodes;
    QVector<Connection> connections;

    // Type de chaque pin d'interface de la fonction
    QVector<PinType>    inputPinTypes;   // taille = numInputs
    QVector<PinType>    outputPinTypes;  // taille = numOutputs

    // Nom de chaque pin d'interface (affiché sur les nodes FN_INPUT/FN_OUTPUT)
    QVector<QString>    inputPinNames;   // taille = numInputs
    QVector<QString>    outputPinNames;  // taille = numOutputs

    float   zoomFactor = 1.0f;
    QPointF viewOffset;

    mutable LutCache lutCache;

    Function() = default;
    Function(int id, const QString& nm, const QColor& col,
             int nIn, int nOut, const QString& folder = {});

    void evaluate();
    void rebuildCache() { lutCache.rebuild(nodes, connections); }
    void invalidateCache() { lutCache.invalidate(); }

    // Synchronise les pin types des nodes FN_INPUT/FN_OUTPUT internes
    // avec inputPinTypes / outputPinTypes de la Function.
    // À appeler après toute modification des types de pins d'interface.
    void syncInternalNodePinTypes();
};

QDataStream& operator<<(QDataStream& out, const Function& f);
QDataStream& operator>>(QDataStream& in,  Function& f);
