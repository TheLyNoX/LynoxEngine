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

    bool regValue     = false;
    quint32 busRegValue = 0;   // REGISTER bus mode (N-bit stored value)

    // ── CONSTANT bus mode ──────────────────────────────────────
    // counter is reused to store the constant bus value (already exists)
    // outputPinTypes[0] != Bit1 means bus mode is active

    // ── LAMP custom colors ─────────────────────────────────────
    QColor lampColorOn  = QColor(0xff, 0xd7, 0x00);
    QColor lampColorOff = QColor(0x2c, 0x3e, 0x50);

    // ── SEG7 options ───────────────────────────────────────────
    // 0=hex, 1=decimal, 2=binary
    int    seg7DisplayMode = 0;
    QColor seg7SegColor    = QColor(0xff, 0x22, 0x22);
    // busInput: if outputPinTypes[0] != Bit1 on the *input* side, use bus input mode
    // (stored as inputPinTypes[0] != Bit1)

    // ── CLOCK options ──────────────────────────────────────────
    bool clockHasEnable  = false;   // extra EN input pin
    bool clockHasInvQ    = false;   // extra Q̄ output pin

    // ── PACK / UNPACK options ──────────────────────────────────
    bool packMsbFirst = false;      // display/pin order MSB at top

    // ── DELAY pipeline ─────────────────────────────────────────
    // numOutputs > 1 → pipeline mode; shiftReg stores intermediate values
    // (shiftReg already exists in Node)

    // ── REGISTER options ───────────────────────────────────────
    bool registerHasReset      = false;
    bool registerResetAsync    = false;  // true=async, false=sync
    bool registerShiftMode     = false;
    int  registerBusWidth      = 1;      // 1 = bit mode, >1 = bus mode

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
