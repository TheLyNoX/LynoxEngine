#include "Node.h"
#include "Function.h"
#include "../simulation/FunctionRegistry.h"
#include <QMap>
#include <QQueue>
#include <algorithm>

void Node::evaluate() {
    if (outputSignals.size() != numOutputs) outputSignals.resize(numOutputs, false);
    if (inputSignals.size()  != numInputs)  inputSignals.resize(numInputs,  false);
    if (outputBusValues.size() != numOutputs) outputBusValues.resize(numOutputs, 0);
    if (inputBusValues.size()  != numInputs)  inputBusValues.resize(numInputs,  0);

    switch (functionId) {

    case FN_REROUTE:
        outputSignals[0]   = numInputs > 0 ? inputSignals[0] : false;
        outputBusValues[0] = numInputs > 0 ? inputBusValues[0] : 0;
        break;

    case FN_NOT:
        outputSignals[0] = numInputs > 0 ? !inputSignals[0] : true;
        break;

    case FN_AND: {
        bool r = true;
        for (bool v : inputSignals) r = r && v;
        outputSignals[0] = r;
        break;
    }

    case FN_OR: {
        bool r = false;
        for (bool v : inputSignals) r = r || v;
        outputSignals[0] = r;
        break;
    }

    case FN_CONSTANT:
        for (int i = 0; i < numOutputs; ++i) outputSignals[i] = state;
        color = state ? QColor(0xff, 0xd7, 0x00) : QColor(0x2c, 0x3e, 0x50);
        break;

    case FN_LAMP:
        if (numInputs >= 1) {
            state = inputSignals[0];
            color = state ? QColor(0xff, 0xd7, 0x00) : QColor(0x2c, 0x3e, 0x50);
        }
        break;

    case FN_CLOCK:
        outputSignals[0] = state;
        color = state ? QColor(0x00, 0xbc, 0xd4) : QColor(0x1a, 0x52, 0x76);
        break;

    case FN_SEG7: {
        int value = 0;
        for (int i = 0; i < std::min(4, numInputs); ++i)
            if (inputSignals[i]) value |= (1 << i);
        static const uint8_t seg[16] = {
            0b0111111, 0b0000110, 0b1011011, 0b1001111,
            0b1100110, 0b1101101, 0b1111101, 0b0000111,
            0b1111111, 0b1101111, 0b1110111, 0b1111100,
            0b0111001, 0b1011110, 0b1111001, 0b1110001
        };
        uint8_t s = seg[value & 0xF];
        for (int i = 0; i < 7 && i < numOutputs; ++i)
            outputSignals[i] = (s >> i) & 1;
        break;
    }

    case FN_DELAY:
        outputSignals[0] = delayedValue;
        color = outputSignals[0] ? QColor(0xf3, 0x9c, 0x12) : QColor(0x44, 0x33, 0x11);
        break;

    case FN_SWITCH:
        outputSignals[0] = state;
        color = state ? QColor(0x00, 0xbc, 0x4a) : QColor(0x1c, 0x3a, 0x28);
        break;

    case FN_REGISTER: {
        bool clkPin  = numInputs > 0 ? inputSignals[0] : false;
        bool dataPin = numInputs > 1 ? inputSignals[1] : false;
        if (clkPin) regValue = dataPin;
        outputSignals[0] = regValue;
        color = regValue ? QColor(0x00, 0xa8, 0x6b) : QColor(0x1a, 0x3a, 0x2a);
        break;
    }

    case FN_INPUT:
        outputSignals[0]   = state;
        outputBusValues[0] = counter;  // réutilise counter pour la valeur bus
        color = state ? QColor(0x27, 0xae, 0x60) : QColor(0x1e, 0x5c, 0x3a);
        break;

    case FN_OUTPUT:
        if (!inputSignals.isEmpty()) {
            state   = inputSignals[0];
            counter = numInputs > 0 ? (int)inputBusValues[0] : 0;
            color = state ? QColor(0xe7, 0x4c, 0x3c) : QColor(0x6b, 0x1a, 0x14);
        }
        break;

    // ─────────────────────────────────────────────
    //  FN_PACK  : N entrées 1-bit → 1 sortie N-bit
    //
    //  La sortie a le type configuré (ex: 8-bit).
    //  Les entrées sont toutes 1-bit, dans l'ordre LSB→MSB.
    //  Entrée 0 = bit 0 (LSB), entrée N-1 = bit N-1 (MSB).
    // ─────────────────────────────────────────────
    case FN_PACK: {
        quint32 packed = 0;
        for (int i = 0; i < numInputs; ++i)
            if (i < inputSignals.size() && inputSignals[i])
                packed |= (1u << i);
        if (numOutputs > 0) {
            outputBusValues[0] = packed;
            outputSignals[0]   = (packed != 0);
        }
        color = QColor(0x6a, 0x0d, 0x91);
        break;
    }

    // ─────────────────────────────────────────────
    //  FN_UNPACK : 1 entrée N-bit → N sorties 1-bit
    //
    //  L'entrée a le type configuré (ex: 8-bit).
    //  Les sorties sont toutes 1-bit, dans l'ordre LSB→MSB.
    //  Sortie 0 = bit 0 (LSB), sortie N-1 = bit N-1 (MSB).
    // ─────────────────────────────────────────────
    case FN_UNPACK: {
        quint32 val = numInputs > 0 ? inputBusValues[0] : 0;
        for (int i = 0; i < numOutputs; ++i)
            outputSignals[i] = (val >> i) & 1u;
        color = QColor(0x0d, 0x6a, 0x91);
        break;
    }

    default: {
        // ── Fonctions utilisateur ─────────────────────────────────────────────
        Function* funcTemplate = FunctionRegistry::instance().findById(functionId);
        if (!funcTemplate) { outputSignals.fill(false); return; }

        if (funcTemplate->lutCache.isValid()
        &&  !funcTemplate->lutCache.islands().isEmpty()
        &&  funcTemplate->lutCache.islands()[0].valid
        &&  !funcTemplate->lutCache.islands()[0].lut.isEmpty())
        {
            const CombIsland& island = funcTemplate->lutCache.islands()[0];

            int mask = 0;
            for (int pi = 0; pi < island.inputPins.size(); ++pi) {
                const NodePin& pin = island.inputPins[pi];
                int fnInputIdx = 0;
                for (const Node& fn : funcTemplate->nodes) {
                    if (fn.functionId == FN_INPUT) {
                        if (fn.id == pin.nodeId) {
                            bool val = fnInputIdx < inputSignals.size()
                                       ? inputSignals[fnInputIdx] : false;
                            if (val) mask |= (1 << pi);
                            break;
                        }
                        ++fnInputIdx;
                    }
                }
            }

            QVector<bool> results = funcTemplate->lutCache.lookup(mask);
            if (!results.isEmpty()) {
                outputSignals.fill(false);
                for (const CombIsland::OutputSink& sink : island.outputSinks) {
                    int outIdx = 0;
                    for (const Node& fn : funcTemplate->nodes) {
                        if (fn.functionId == FN_OUTPUT) {
                            if (fn.id == sink.nodeId && fn.numInputs > 0
                            &&  sink.inputIndex == 0)
                            {
                                if (outIdx < outputSignals.size()
                                &&  sink.lutOutputIndex < results.size())
                                    outputSignals[outIdx] = results[sink.lutOutputIndex];
                                break;
                            }
                            ++outIdx;
                        }
                    }
                }
                break;
            }
        }

        // ── Chemin lent : copie locale + propagation topo ─────────────────────
        Function localFunc = *funcTemplate;

        int idx = 0;
        for (Node& fn : localFunc.nodes) {
            if (fn.functionId == FN_INPUT && idx < inputSignals.size()) {
                fn.state = inputSignals[idx];
                fn.outputSignals.resize(1);
                fn.outputSignals[0] = inputSignals[idx];
                ++idx;
            }
        }

        localFunc.outputSignals.resize(localFunc.numOutputs, false);
        localFunc.evaluate();

        outputSignals.resize(numOutputs, false);
        int out = 0;
        for (const Node& fn : localFunc.nodes)
            if (fn.functionId == FN_OUTPUT && out < numOutputs)
                outputSignals[out++] = fn.inputSignals.isEmpty() ? false : fn.inputSignals[0];
        break;
    }

    }
}

// ─────────────────────────────────────────────
//  Serialization  (version 3 : pin types)
// ─────────────────────────────────────────────
QDataStream& operator<<(QDataStream& out, const Node& n) {
    out << n.id << n.functionId << n.name
        << n.x << n.y << n.width << n.height
        << n.numInputs << n.numOutputs
        << n.inputSignals << n.outputSignals
        << n.color << n.state
        << n.prevClock << n.ffQ << n.counter << n.shiftReg << n.delayedValue
        << n.clockHighTicks << n.clockLowTicks << n.clockTickCount
        << n.delayTicks << n.delayTickCount
        << n.regValue;

    // v3 : pin types + bus values
    quint32 nIn  = quint32(n.inputPinTypes.size());
    quint32 nOut = quint32(n.outputPinTypes.size());
    out << nIn;
    for (quint32 i = 0; i < nIn; ++i)
        out << static_cast<quint8>(n.inputPinTypes[i]);
    out << nOut;
    for (quint32 i = 0; i < nOut; ++i)
        out << static_cast<quint8>(n.outputPinTypes[i]);

    return out;
}

QDataStream& operator>>(QDataStream& in, Node& n) {
    in >> n.id >> n.functionId >> n.name
       >> n.x >> n.y >> n.width >> n.height
       >> n.numInputs >> n.numOutputs
       >> n.inputSignals >> n.outputSignals
       >> n.color >> n.state
       >> n.prevClock >> n.ffQ >> n.counter >> n.shiftReg >> n.delayedValue
       >> n.clockHighTicks >> n.clockLowTicks >> n.clockTickCount
       >> n.delayTicks >> n.delayTickCount
       >> n.regValue;

    n.inputBusValues.resize(n.numInputs, 0);
    n.outputBusValues.resize(n.numOutputs, 0);

    n.inputPinTypes.resize(n.numInputs, PinTypeId::Bit1);
    n.outputPinTypes.resize(n.numOutputs, PinTypeId::Bit1);
    if (!in.atEnd()) {
        quint32 nIn = 0; in >> nIn;
        for (quint32 i = 0; i < nIn; ++i) {
            quint8 pt = 0; in >> pt;
            if (i < quint32(n.inputPinTypes.size()))
                n.inputPinTypes[i] = pt;
        }
    }
    if (!in.atEnd()) {
        quint32 nOut = 0; in >> nOut;
        for (quint32 i = 0; i < nOut; ++i) {
            quint8 pt = 0; in >> pt;
            if (i < quint32(n.outputPinTypes.size()))
                n.outputPinTypes[i] = pt;
        }
    }

    return in;
}
