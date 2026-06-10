#include "LutCache.h"
#include "FunctionRegistry.h"
#include "../core/Function.h"
#include "../core/Constants.h"

#include <QMap>
#include <QSet>
#include <QQueue>

// ─────────────────────────────────────────────────────────────────────────────
//  ARCHITECTURE CORRIGÉE
//
//  Le problème fondamental des versions précédentes :
//  On essayait de faire coexister deux passes d'évaluation (LUT + topo)
//  qui se marchaient dessus sur les inputSignals des nœuds.
//
//  Solution correcte et simple :
//  1. Toujours faire une propagation topologique complète du graphe principal.
//     → Reset propre des inputSignals avant chaque évaluation.
//     → Les câbles supprimés ne laissent plus de valeurs périmées.
//     → La lampe reçoit toujours le bon signal.
//
//  2. La LUT sert UNIQUEMENT à accélérer l'évaluation des sous-fonctions
//     utilisateur imbriquées (dans Node::evaluate() cas default).
//     Le graphe principal (GridWidget) utilise toujours la propagation topo.
//
//  Gain réel : les fonctions imbriquées profondément (ex: un additionneur
//  fait de NAND, lui-même dans une ALU, etc.) sont évaluées en O(1) par
//  lookup LUT au lieu de O(2^k * profondeur). C'est là que le gain est massif.
//  Le graphe de surface reste topo car il a peu de nœuds en pratique.
// ─────────────────────────────────────────────────────────────────────────────

bool LutCache::isStateful(int fid) {
    return fid == FN_CLOCK || fid == FN_DELAY || fid == FN_REGISTER;
}


static bool isSource(int fid) {
    return fid == FN_INPUT || fid == FN_CONSTANT || fid == FN_SWITCH
        || LutCache::isStateful(fid);
}

static bool isSink(int fid) {
    return fid == FN_OUTPUT || fid == FN_LAMP
        || LutCache::isStateful(fid);
}

static bool isBody(int fid) {
    return !LutCache::isStateful(fid)
        && fid != FN_INPUT
        && fid != FN_OUTPUT
        && fid != FN_LAMP;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Tri topologique (Kahn) — utilisé pour le rebuild de la LUT des sous-fonctions
// ─────────────────────────────────────────────────────────────────────────────

QVector<int> LutCache::topoSort(const QVector<int>& nodeIds,
                                 const QVector<Node>& /*nodes*/,
                                 const QVector<Connection>& conns)
{
    QSet<int> inSet(nodeIds.begin(), nodeIds.end());
    QMap<int, int> inDegree;
    QMap<int, QVector<int>> successors;
    for (int id : nodeIds) { inDegree[id] = 0; successors[id] = {}; }

    for (const Connection& c : conns) {
        if (inSet.contains(c.fromNodeId) && inSet.contains(c.toNodeId)) {
            inDegree[c.toNodeId]++;
            successors[c.fromNodeId].append(c.toNodeId);
        }
    }

    QQueue<int> queue;
    for (int id : nodeIds)
        if (inDegree[id] == 0) queue.enqueue(id);

    QVector<int> order;
    order.reserve(nodeIds.size());
    while (!queue.isEmpty()) {
        int cur = queue.dequeue();
        order.append(cur);
        for (int succ : successors[cur])
            if (--inDegree[succ] == 0) queue.enqueue(succ);
    }
    for (int id : nodeIds)
        if (!order.contains(id)) order.append(id);
    return order;
}

// ─────────────────────────────────────────────────────────────────────────────
//  evalIsland  —  évalue un îlot pour un masque d'entrée donné (rebuild uniquement)
// ─────────────────────────────────────────────────────────────────────────────

QVector<bool> LutCache::evalIsland(const CombIsland& island,
                                    int inputMask,
                                    const QVector<Node>& nodes,
                                    const QVector<Connection>& conns)
{
    // Copie locale, tous les inputSignals à zéro
    QMap<int, Node> local;
    for (const Node& n : nodes)
        if (island.bodyNodeIds.contains(n.id))
            local[n.id] = n;
    for (auto& n : local)
        n.inputSignals.fill(false);

    // Injecter les entrées depuis le masque
    for (const Connection& c : conns) {
        for (int i = 0; i < island.inputPins.size(); ++i) {
            const NodePin& src = island.inputPins[i];
            if (c.fromNodeId      == src.nodeId
            &&  c.fromOutputIndex == src.outputIndex
            &&  local.contains(c.toNodeId))
            {
                bool val = (inputMask >> i) & 1;
                Node& dest = local[c.toNodeId];
                if (c.toInputIndex < dest.inputSignals.size())
                    dest.inputSignals[c.toInputIndex] = val;
            }
        }
    }

    // Évaluer en ordre topologique et propager body→body
    for (int id : island.bodyNodeIds) {
        if (!local.contains(id)) continue;
        Node& n = local[id];
        n.evaluate();
        for (const Connection& c : conns) {
            if (c.fromNodeId == id && local.contains(c.toNodeId)) {
                Node& dest = local[c.toNodeId];
                bool sig = c.fromOutputIndex < n.outputSignals.size()
                           ? n.outputSignals[c.fromOutputIndex] : false;
                if (c.toInputIndex < dest.inputSignals.size())
                    dest.inputSignals[c.toInputIndex] = sig;
            }
        }
    }

    // Collecter les sorties
    QVector<bool> result(island.outputSinks.size(), false);
    for (const CombIsland::OutputSink& sink : island.outputSinks) {
        for (const Connection& c : conns) {
            if (c.toNodeId     == sink.nodeId
            &&  c.toInputIndex == sink.inputIndex
            &&  local.contains(c.fromNodeId))
            {
                const Node& srcN = local[c.fromNodeId];
                bool val = c.fromOutputIndex < srcN.outputSignals.size()
                           ? srcN.outputSignals[c.fromOutputIndex] : false;
                result[sink.lutOutputIndex] = val;
                break;
            }
        }
    }
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
//  rebuild()  —  construit la LUT pour les sous-fonctions imbriquées
// ─────────────────────────────────────────────────────────────────────────────

void LutCache::rebuild(const QVector<Node>& nodes,
                       const QVector<Connection>& connections)
{
    m_islands.clear();
    m_valid = false;

    if (nodes.isEmpty()) return;

    QMap<int, const Node*> nodeMap;
    for (const Node& n : nodes) nodeMap[n.id] = &n;

    QVector<int> bodyIds;
    for (const Node& n : nodes)
        if (isBody(n.functionId)) bodyIds.append(n.id);

    if (bodyIds.isEmpty()) {
        // Graphe trivial : on marque valid mais sans LUT
        // evaluate() utilisera la propagation topo directement
        m_valid = true;
        return;
    }

    CombIsland island;
    island.bodyNodeIds = topoSort(bodyIds, nodes, connections);

    // inputPins : connexions source→body
    QSet<NodePin> inputPinSet;
    for (const Connection& c : connections) {
        const Node* src = nodeMap.value(c.fromNodeId);
        const Node* dst = nodeMap.value(c.toNodeId);
        if (!src || !dst) continue;
        if (isSource(src->functionId) && isBody(dst->functionId)) {
            NodePin p; p.nodeId = src->id; p.outputIndex = c.fromOutputIndex;
            inputPinSet.insert(p);
        }
    }
    island.inputPins = inputPinSet.values().toVector();

    if (island.inputPins.size() > MAX_LUT_INPUTS) {
        m_valid = false;
        return;
    }

    // outputSinks : connexions body→sink
    int sinkIdx = 0;
    for (const Connection& c : connections) {
        const Node* src = nodeMap.value(c.fromNodeId);
        const Node* dst = nodeMap.value(c.toNodeId);
        if (!src || !dst) continue;
        if (isBody(src->functionId) && isSink(dst->functionId)) {
            CombIsland::OutputSink sink;
            sink.nodeId         = dst->id;
            sink.inputIndex     = c.toInputIndex;
            sink.lutOutputIndex = sinkIdx++;
            island.outputSinks.append(sink);
        }
    }

    // Précalcul de la LUT
    int rows = 1 << island.inputPins.size();
    island.lut.resize(rows);
    for (int mask = 0; mask < rows; ++mask)
        island.lut[mask] = evalIsland(island, mask, nodes, connections);

    island.valid = true;
    m_islands.append(island);
    m_valid = true;
}

void LutCache::invalidate() {
    for (CombIsland& i : m_islands) i.valid = false;
    m_valid = false;
}

// ─────────────────────────────────────────────────────────────────────────────
//  evaluate()
//
//  Propagation topologique COMPLÈTE et CORRECTE du graphe.
//
//  RÈGLE FONDAMENTALE :
//  Avant chaque évaluation, tous les inputSignals sont remis à false.
//  Ensuite on propage connexion par connexion en ordre topo.
//  Cela garantit :
//    - Une connexion supprimée ne laisse jamais de signal résiduel.
//    - Un AND avec une entrée non connectée reçoit bien false sur ce pin.
//    - La lampe s'allume exactement quand son input est true.
//
//  La LUT n'est PAS utilisée ici pour le graphe de surface.
//  Elle est utilisée dans Node::evaluate() pour les sous-fonctions.
// ─────────────────────────────────────────────────────────────────────────────

bool LutCache::evaluate(QVector<Node>& nodes,
                        QVector<Connection>& connections)
{
    // On délègue à la propagation topo correcte
    return propagateFull(nodes, connections);
}

bool LutCache::propagateFull(QVector<Node>& nodes,
                              QVector<Connection>& connections)
{
    QMap<int, Node*> nodeMap;
    for (Node& n : nodes) nodeMap[n.id] = &n;

    // Snapshot pour détecter les changements
    QVector<bool> prevOutputs;
    prevOutputs.reserve(nodes.size() * 4);
    for (const Node& n : nodes)
        for (bool v : n.outputSignals) prevOutputs.append(v);

    // ── Ordre topologique sur tous les nœuds ─────────────────────────────────
    // On calcule l'ordre topo une seule fois par appel.
    // Pour un graphe de surface (quelques dizaines de nœuds max), c'est O(N).
    QVector<int> allIds;
    allIds.reserve(nodes.size());
    for (const Node& n : nodes) allIds.append(n.id);
    QVector<int> order = topoSort(allIds, nodes, connections);

    // ── Reset de tous les inputSignals à false ────────────────────────────────
    // CRUCIAL : garantit qu'une connexion supprimée ne laisse pas de signal.
    // Les nœuds stateful (CLOCK, DELAY, REGISTER) conservent leur state interne
    // mais leurs inputSignals (données entrantes) sont bien remis à zéro —
    // ils seront rechargés par les connexions actives ci-dessous.
    for (Node& n : nodes) {
        n.inputSignals.fill(false); n.inputSignals.resize(n.numInputs, false);
        n.inputBusValues.fill(0);  n.inputBusValues.resize(n.numInputs, 0);
        if (n.outputSignals.size() != n.numOutputs)
            n.outputSignals.resize(n.numOutputs, false);
        if (n.outputBusValues.size() != n.numOutputs)
            n.outputBusValues.resize(n.numOutputs, 0);
    }

    // ── Propagation en ordre topologique ─────────────────────────────────────
    for (int id : order) {
        Node* n = nodeMap.value(id);
        if (!n) continue;

        // Évaluer ce nœud avec ses inputSignals actuels
        n->evaluate();

        // Propager ses outputs (bit ET bus) vers les successeurs via les connexions
        for (Connection& c : connections) {
            if (c.fromNodeId != id) continue;
            bool    sig = c.fromOutputIndex < n->outputSignals.size()
                          ? n->outputSignals[c.fromOutputIndex] : false;
            quint32 bus = c.fromOutputIndex < n->outputBusValues.size()
                          ? n->outputBusValues[c.fromOutputIndex] : 0;
            c.active   = sig || (bus != 0);
            c.busValue = bus;
            Node* to = nodeMap.value(c.toNodeId);
            if (to) {
                if (c.toInputIndex < to->inputSignals.size())
                    to->inputSignals[c.toInputIndex] = sig;
                if (c.toInputIndex < to->inputBusValues.size())
                    to->inputBusValues[c.toInputIndex] = bus;
            }
        }
    }

    // Détecter les changements
    int idx = 0;
    for (const Node& n : nodes)
        for (bool v : n.outputSignals)
            if (idx < prevOutputs.size() && prevOutputs[idx++] != v) return true;
    return false;
}

// ─────────────────────────────────────────────────────────────────────────────
//  lookup()  —  utilisé par Node::evaluate() pour les sous-fonctions
// ─────────────────────────────────────────────────────────────────────────────

QVector<bool> LutCache::lookup(int inputMask) const {
    if (m_islands.isEmpty()) return {};
    const CombIsland& island = m_islands[0];
    if (!island.valid || island.lut.isEmpty()) return {};
    if (inputMask < 0 || inputMask >= island.lut.size()) return {};
    return island.lut[inputMask];
}
