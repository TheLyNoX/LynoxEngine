#pragma once

#include <QColor>
#include <QVector>
#include <QPointF>
#include <QString>
#include <QDataStream>
#include "Constants.h"
#include "Connection.h"
#include "PinType.h"

// ─────────────────────────────────────────────
//  Node
// ─────────────────────────────────────────────
struct Node {
    int     id         = 0;
    int     functionId = 0;
    QString name;
    QColor  color      = Qt::gray;

    int numInputs  = 0;
    int numOutputs = 0;
    int x = 0;
    int y = 0;
    int width  = 2;
    int height = 1;

    bool isSelected = false;
    bool state      = false;

    bool prevClock = false;
    bool ffQ       = false;
    int  counter   = 0;
    QVector<bool> shiftReg;

    bool delayedValue = false;

    int clockHighTicks  = 1;
    int clockLowTicks   = 1;
    int clockTickCount  = 0;

    int delayTicks     = 1;
    int delayTickCount = 0;

    bool regValue = false;

    QVector<bool>    inputSignals;
    QVector<bool>    outputSignals;

    // Valeurs bus multi-bit (une entrée/sortie par index)
    QVector<quint32> inputBusValues;
    QVector<quint32> outputBusValues;

    // Type de chaque pin (taille = numInputs / numOutputs)
    QVector<PinType> inputPinTypes;
    QVector<PinType> outputPinTypes;

    Node() = default;
    Node(int nIn, int nOut)
        : numInputs(nIn), numOutputs(nOut),
          inputSignals(nIn, false), outputSignals(nOut, false),
          inputBusValues(nIn, 0), outputBusValues(nOut, 0),
          inputPinTypes(nIn, PinTypeId::Bit1), outputPinTypes(nOut, PinTypeId::Bit1) {}

    void evaluate();

    // Helpers
    PinType inputType(int i)  const { return (i < inputPinTypes.size())  ? inputPinTypes[i]  : PinTypeId::Bit1; }
    PinType outputType(int i) const { return (i < outputPinTypes.size()) ? outputPinTypes[i] : PinTypeId::Bit1; }
};

QDataStream& operator<<(QDataStream& out, const Node& n);
QDataStream& operator>>(QDataStream& in,  Node& n);
