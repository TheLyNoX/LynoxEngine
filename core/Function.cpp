#include "Function.h"
#include <QMap>

// ─────────────────────────────────────────────
//  Function constructor
//
//  Crée automatiquement les nodes FN_INPUT et FN_OUTPUT
//  avec le bon type de pin (Bit1 par défaut, puis
//  syncInternalNodePinTypes() pour appliquer les types custom).
// ─────────────────────────────────────────────
Function::Function(int id, const QString& nm, const QColor& col,
                   int nIn, int nOut, const QString& folder)
    : functionId(id), name(nm), folderName(folder), color(col),
      numInputs(nIn), numOutputs(nOut),
      inputSignals(nIn, false), outputSignals(nOut, false),
      inputPinTypes(nIn, PinTypeId::Bit1), outputPinTypes(nOut, PinTypeId::Bit1)
{
    int nodeId = 0;
    for (int i = 0; i < numInputs; ++i) {
        Node n;
        n.id         = nodeId++;
        n.functionId = FN_INPUT;
        n.name       = QString("In %1").arg(i);
        n.x = 0; n.y = i * 2;
        n.width = 2; n.height = 1;
        n.numInputs = 0; n.numOutputs = 1;
        n.outputSignals = {false};
        n.outputPinTypes = {PinTypeId::Bit1};
        n.color = QColor(0x27, 0xae, 0x60);
        n.state = false;
        nodes.append(n);
    }
    for (int i = 0; i < numOutputs; ++i) {
        Node n;
        n.id         = nodeId++;
        n.functionId = FN_OUTPUT;
        n.name       = QString("Out %1").arg(i);
        n.x = 10; n.y = i * 2;
        n.width = 2; n.height = 1;
        n.numInputs = 1; n.numOutputs = 0;
        n.inputSignals = {false};
        n.inputPinTypes = {PinTypeId::Bit1};
        n.color = QColor(0xc0, 0x39, 0x2b);
        nodes.append(n);
    }
}

// ─────────────────────────────────────────────
//  syncInternalNodePinTypes
//
//  Parcourt les nodes FN_INPUT et FN_OUTPUT du graphe interne
//  et leur assigne le type de pin correspondant dans
//  inputPinTypes / outputPinTypes.
//
//  C'est LE correctif du bug "tous les pins restent en 1-bit
//  dans le graph d'une fonction custom".
// ─────────────────────────────────────────────
void Function::syncInternalNodePinTypes() {
    int inIdx  = 0;
    int outIdx = 0;

    for (Node& n : nodes) {
        if (n.functionId == FN_INPUT) {
            PinType pt = (inIdx < inputPinTypes.size())
                         ? inputPinTypes[inIdx] : PinTypeId::Bit1;
            // Le FN_INPUT expose 1 sortie vers l'intérieur de la fonction
            n.outputPinTypes.resize(1);
            n.outputPinTypes[0] = pt;
            // Pas d'entrée sur FN_INPUT
            n.inputPinTypes.clear();
            ++inIdx;
        }
        else if (n.functionId == FN_OUTPUT) {
            PinType pt = (outIdx < outputPinTypes.size())
                         ? outputPinTypes[outIdx] : PinTypeId::Bit1;
            // Le FN_OUTPUT a 1 entrée depuis l'intérieur de la fonction
            n.inputPinTypes.resize(1);
            n.inputPinTypes[0] = pt;
            n.outputPinTypes.clear();
            ++outIdx;
        }
    }
}

// ─────────────────────────────────────────────
//  Function::evaluate()
// ─────────────────────────────────────────────
void Function::evaluate() {
    // Injecter les inputSignals dans les nœuds FN_INPUT
    int idx = 0;
    for (Node& n : nodes) {
        if (n.functionId == FN_INPUT && idx < inputSignals.size()) {
            n.outputSignals.resize(1);
            n.outputSignals[0] = inputSignals[idx];
            n.state = inputSignals[idx];
            ++idx;
        }
    }

    if (lutCache.isValid()) {
        lutCache.evaluate(nodes, connections);
    } else {
        QMap<int, Node*> map;
        for (Node& n : nodes) map[n.id] = &n;

        for (Node& n : nodes) {
            if (n.inputSignals.size()  != n.numInputs)
                n.inputSignals.resize(n.numInputs, false);
            if (n.outputSignals.size() != n.numOutputs)
                n.outputSignals.resize(n.numOutputs, false);
            if (n.inputBusValues.size()  != n.numInputs)
                n.inputBusValues.resize(n.numInputs, 0);
            if (n.outputBusValues.size() != n.numOutputs)
                n.outputBusValues.resize(n.numOutputs, 0);
        }

        bool changed = true;
        int  guard   = 100;
        while (changed && guard-- > 0) {
            changed = false;
            for (Node& n : nodes) {
                QVector<bool>    prevSig = n.outputSignals;
                QVector<quint32> prevBus = n.outputBusValues;
                n.evaluate();
                if (n.outputSignals != prevSig || n.outputBusValues != prevBus)
                    changed = true;
            }
            for (Connection& c : connections) {
                Node* from = map.value(c.fromNodeId);
                Node* to   = map.value(c.toNodeId);
                if (!from || !to) continue;

                bool sig = (c.fromOutputIndex < from->outputSignals.size())
                            ? from->outputSignals[c.fromOutputIndex] : false;
                quint32 bus = (c.fromOutputIndex < from->outputBusValues.size())
                            ? from->outputBusValues[c.fromOutputIndex] : 0;

                c.active   = sig || (bus != 0);
                c.busValue = bus;

                if (c.toInputIndex < to->inputSignals.size())
                    to->inputSignals[c.toInputIndex] = sig;
                if (c.toInputIndex < to->inputBusValues.size())
                    to->inputBusValues[c.toInputIndex] = bus;
            }
        }
    }

    // Extraire les outputs depuis les nœuds FN_OUTPUT
    outputSignals.resize(numOutputs, false);
    int out = 0;
    for (const Node& n : nodes)
        if (n.functionId == FN_OUTPUT && out < numOutputs)
            outputSignals[out++] = n.inputSignals.isEmpty() ? false : n.inputSignals[0];
}

// ─────────────────────────────────────────────
//  Serialization  (v3 : pin types)
// ─────────────────────────────────────────────
QDataStream& operator<<(QDataStream& out, const Function& f) {
    out << f.functionId << f.name << f.index << f.folderName
        << f.color << f.numInputs << f.numOutputs
        << f.inputSignals << f.outputSignals
        << f.nodes << f.connections
        << f.zoomFactor << f.viewOffset;

    quint32 nIn  = quint32(f.inputPinTypes.size());
    quint32 nOut = quint32(f.outputPinTypes.size());
    out << nIn;
    for (quint32 i = 0; i < nIn; ++i)
        out << static_cast<quint8>(f.inputPinTypes[i]);
    out << nOut;
    for (quint32 i = 0; i < nOut; ++i)
        out << static_cast<quint8>(f.outputPinTypes[i]);

    return out;
}

QDataStream& operator>>(QDataStream& in, Function& f) {
    in >> f.functionId >> f.name >> f.index >> f.folderName
       >> f.color >> f.numInputs >> f.numOutputs
       >> f.inputSignals >> f.outputSignals
       >> f.nodes >> f.connections
       >> f.zoomFactor >> f.viewOffset;

    f.inputPinTypes.resize(f.numInputs, PinTypeId::Bit1);
    f.outputPinTypes.resize(f.numOutputs, PinTypeId::Bit1);

    if (!in.atEnd()) {
        quint32 nIn = 0; in >> nIn;
        for (quint32 i = 0; i < nIn; ++i) {
            quint8 pt = 0; in >> pt;
            if (i < quint32(f.inputPinTypes.size()))
                f.inputPinTypes[i] = pt;
        }
    }
    if (!in.atEnd()) {
        quint32 nOut = 0; in >> nOut;
        for (quint32 i = 0; i < nOut; ++i) {
            quint8 pt = 0; in >> pt;
            if (i < quint32(f.outputPinTypes.size()))
                f.outputPinTypes[i] = pt;
        }
    }

    // Après désérialisation : synchroniser les types internes
    f.syncInternalNodePinTypes();
    f.lutCache.rebuild(f.nodes, f.connections);
    return in;
}
