#pragma once

#include <vector>
#include "../core/Function.h"
#include "../core/Node.h"

// ─────────────────────────────────────────────
//  FunctionRegistry  (Information Expert / Singleton)
//
//  Single source of truth for all Function and Folder objects,
//  and for unique ID generation.
// ─────────────────────────────────────────────
class FunctionRegistry {
public:
    static FunctionRegistry& instance();

    // ── Data access ──
    std::vector<Function>& functions();
    std::vector<Folder>&   folders();

    const std::vector<Function>& functions() const;
    const std::vector<Folder>&   folders()   const;

    // ── Lookup ──
    Function*       findById(int id);
    const Function* findById(int id) const;

    // ── Unique ID generation ──
    int nextNodeId();
    int nextFunctionId();

    // ── Lifecycle ──
    void clear();

private:
    FunctionRegistry() = default;

    std::vector<Function> m_functions;
    std::vector<Folder>   m_folders;
    int m_nodeIdCounter = 1;
};