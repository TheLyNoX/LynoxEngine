#include "FunctionRegistry.h"
#include <algorithm>

FunctionRegistry& FunctionRegistry::instance() {
    static FunctionRegistry reg;
    return reg;
}

std::vector<Function>& FunctionRegistry::functions() { return m_functions; }
std::vector<Folder>&   FunctionRegistry::folders()   { return m_folders; }

const std::vector<Function>& FunctionRegistry::functions() const { return m_functions; }
const std::vector<Folder>&   FunctionRegistry::folders()   const { return m_folders; }

Function* FunctionRegistry::findById(int id) {
    auto it = std::find_if(m_functions.begin(), m_functions.end(),
                           [id](const Function& f){ return f.functionId == id; });
    return it != m_functions.end() ? &(*it) : nullptr;
}

const Function* FunctionRegistry::findById(int id) const {
    auto it = std::find_if(m_functions.begin(), m_functions.end(),
                           [id](const Function& f){ return f.functionId == id; });
    return it != m_functions.end() ? &(*it) : nullptr;
}

int FunctionRegistry::nextNodeId() {
    return m_nodeIdCounter++;
}

int FunctionRegistry::nextFunctionId() {
    int maxId = FN_USER_BASE - 1;
    for (const Function& f : m_functions)
        maxId = std::max(maxId, f.functionId);
    return maxId + 1;
}

void FunctionRegistry::clear() {
    m_functions.clear();
    m_folders.clear();
}