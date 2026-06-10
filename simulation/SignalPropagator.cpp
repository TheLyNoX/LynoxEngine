#include "SignalPropagator.h"
#include <QMap>
#include <QQueue>
#include <algorithm>

bool SignalPropagator::propagate(QVector<Node>& nodes,
                                 QVector<Connection>& connections,
                                 int /*maxIterations*/,
                                 LutCache* lut)
{
    if (lut) {
        return lut->evaluate(nodes, connections);
    }

    // Fallback sans LutCache : propagation topo directe
    QMap<int, Node*> map;
    for (Node& n : nodes) map[n.id] = &n;

    // Calcul de l'ordre topologique (Kahn)
    QMap<int, int> inDegree;
    QMap<int, QVector<int>> successors;
    for (const Node& n : nodes) { inDegree[n.id] = 0; successors[n.id] = {}; }
    for (const Connection& c : connections) {
        if (map.contains(c.fromNodeId) && map.contains(c.toNodeId)) {
            inDegree[c.toNodeId]++;
            successors[c.fromNodeId].append(c.toNodeId);
        }
    }
    QQueue<int> queue;
    for (const Node& n : nodes)
        if (inDegree[n.id] == 0) queue.enqueue(n.id);
    QVector<int> order;
    order.reserve(nodes.size());
    while (!queue.isEmpty()) {
        int cur = queue.dequeue();
        order.append(cur);
        for (int succ : successors[cur])
            if (--inDegree[succ] == 0) queue.enqueue(succ);
    }
    for (const Node& n : nodes)
        if (!order.contains(n.id)) order.append(n.id);

    // Snapshot
    QVector<bool>    prevSig;
    QVector<quint32> prevBus;
    for (const Node& n : nodes) {
        for (bool v    : n.outputSignals)   prevSig.append(v);
        for (quint32 v : n.outputBusValues) prevBus.append(v);
    }

    // Reset des inputs
    for (Node& n : nodes) {
        n.inputSignals.fill(false);
        n.inputSignals.resize(n.numInputs, false);
        n.inputBusValues.fill(0);
        n.inputBusValues.resize(n.numInputs, 0);
        if (n.outputSignals.size()   != n.numOutputs) n.outputSignals.resize(n.numOutputs, false);
        if (n.outputBusValues.size() != n.numOutputs) n.outputBusValues.resize(n.numOutputs, 0);
    }

    // Propagation topo
    for (int id : order) {
        Node* n = map.value(id);
        if (!n) continue;
        n->evaluate();
        for (Connection& c : connections) {
            if (c.fromNodeId != id) continue;
            bool    sig = (c.fromOutputIndex < n->outputSignals.size())
                          ? n->outputSignals[c.fromOutputIndex] : false;
            quint32 bus = (c.fromOutputIndex < n->outputBusValues.size())
                          ? n->outputBusValues[c.fromOutputIndex] : 0;
            c.active   = sig || (bus != 0);
            c.busValue = bus;
            Node* to = map.value(c.toNodeId);
            if (to) {
                if (c.toInputIndex < to->inputSignals.size())
                    to->inputSignals[c.toInputIndex] = sig;
                if (c.toInputIndex < to->inputBusValues.size())
                    to->inputBusValues[c.toInputIndex] = bus;
            }
        }
    }

    int idx = 0;
    for (const Node& n : nodes)
        for (bool v : n.outputSignals)
            if (idx < prevSig.size() && prevSig[idx++] != v) return true;
    return false;
}

bool SignalPropagator::tickClock(QVector<Node>& nodes,
                                 QVector<Connection>& connections,
                                 LutCache* lut)
{
    bool any = false;
    for (Node& n : nodes) {
        if (n.functionId == FN_CLOCK) {
            n.clockTickCount++;
            int period = n.state ? n.clockHighTicks : n.clockLowTicks;
            if (period < 1) period = 1;
            if (n.clockTickCount >= period) {
                n.state = !n.state;
                n.clockTickCount = 0;
            }
            any = true;
        }
        if (n.functionId == FN_DELAY) {
            n.delayTickCount++;
            if (n.delayTickCount >= std::max(1, n.delayTicks)) {
                bool dataIn = n.numInputs > 0 ? n.inputSignals[0] : false;
                if (n.numOutputs > 1) {
                    // Pipeline mode: shift the register
                    int stages = n.numOutputs;
                    if (n.shiftReg.size() != stages) n.shiftReg.resize(stages, false);
                    // shift right
                    for (int s = stages - 1; s > 0; --s)
                        n.shiftReg[s] = n.shiftReg[s - 1];
                    n.shiftReg[0] = dataIn;
                    // outputs: shiftReg[0] = 1 tick delayed, shiftReg[N-1] = N ticks delayed
                    for (int s = 0; s < stages; ++s)
                        n.outputSignals[s] = n.shiftReg[s];
                } else {
                    n.delayedValue = dataIn;
                }
                n.delayTickCount = 0;
            }
            any = true;
        }
    }
    if (any) propagate(nodes, connections, 100, lut);
    return any;
}
