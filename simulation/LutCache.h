#pragma once

#include <QVector>
#include <QHash>
#include "../core/Node.h"
#include "../core/Connection.h"

// ─────────────────────────────────────────────────────────────────────────────
//  LutCache  —  Optimisation pour les sous-fonctions imbriquées
//
//  PRINCIPE RÉVISÉ :
//  La LUT n'est PAS utilisée pour le graphe de surface (GridWidget).
//  Elle est utilisée dans Node::evaluate() pour les sous-fonctions utilisateur :
//  quand un nœud de type "fonction user" est évalué, on fait un lookup O(1)
//  dans la LUT au lieu d'une propagation itérative O(N * 2^k).
//
//  Le graphe de surface est toujours évalué par propagateFull() :
//  propagation topologique avec reset complet des inputSignals à chaque fois.
//  Cela garantit la correction (câbles supprimés, signaux résiduels, etc.).
//
//  GAIN RÉEL :
//  Pour une ALU 8 bits faite de fonctions imbriquées (additionneur → NAND → …),
//  chaque appel à un nœud "additionneur" est O(1) au lieu de O(2^16 * profondeur).
//  Le graphe de surface (quelques dizaines de nœuds) reste topo, ce qui est
//  déjà O(N) et ne nécessite pas de LUT.
//
//  COMPLEXITÉ :
//    rebuild  : O(2^k * |corps|)   k = nb d'entrées de la sous-fonction
//    evaluate : O(N)               propagation topo sur le graphe complet
// ─────────────────────────────────────────────────────────────────────────────

constexpr int MAX_LUT_INPUTS = 20;

// ── Pin global identifiant un output d'un nœud précis ────────────────────────
struct NodePin {
    int nodeId      = -1;
    int outputIndex =  0;
    bool operator==(const NodePin& o) const {
        return nodeId == o.nodeId && outputIndex == o.outputIndex;
    }
};
inline uint qHash(const NodePin& p, uint seed = 0) {
    return qHash(p.nodeId, seed) ^ qHash(p.outputIndex, seed + 1);
}

// ── Un îlot combinatoire (pour les sous-fonctions) ───────────────────────────
struct CombIsland {
    QVector<NodePin> inputPins;
    QVector<int>     bodyNodeIds;

    struct OutputSink {
        int nodeId;
        int inputIndex;
        int lutOutputIndex;
    };
    QVector<OutputSink> outputSinks;

    QVector<QVector<bool>> lut;
    bool valid = false;
};

// ── Cache complet pour une Function ──────────────────────────────────────────
class LutCache {
public:
    // Reconstruit la LUT. À appeler après toute modification de la Function.
    void rebuild(const QVector<Node>& nodes,
                 const QVector<Connection>& connections);

    void invalidate();
    bool isValid() const { return m_valid; }

    static bool isStateful(int functionId);

    // Évalue le graphe par propagation topologique complète avec reset des inputs.
    // Retourne true si au moins un output a changé.
    bool evaluate(QVector<Node>& nodes,
                  QVector<Connection>& connections);

    // Lookup LUT pour une sous-fonction : retourne le vecteur de sorties
    // correspondant au masque d'entrée donné. Utilisé par Node::evaluate().
    // Retourne un vecteur vide si la LUT n'est pas disponible.
    QVector<bool> lookup(int inputMask) const;

    // Accès aux îlots pour Node::evaluate()
    const QVector<CombIsland>& islands() const { return m_islands; }

private:
    static QVector<int> topoSort(const QVector<int>& nodeIds,
                                  const QVector<Node>& nodes,
                                  const QVector<Connection>& conns);

    static QVector<bool> evalIsland(const CombIsland& island,
                                     int inputMask,
                                     const QVector<Node>& nodes,
                                     const QVector<Connection>& conns);

    // Propagation topo complète — cœur de evaluate()
    static bool propagateFull(QVector<Node>& nodes,
                               QVector<Connection>& connections);

    QVector<CombIsland> m_islands;
    bool m_valid = false;
};
