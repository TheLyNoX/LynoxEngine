#include "PluginManager.h"
#include "../simulation/FunctionRegistry.h"
#include <QSettings>
#include <algorithm>

PluginManager& PluginManager::instance() {
    static PluginManager mgr;
    return mgr;
}

void PluginManager::registerPlugin(std::unique_ptr<IPlugin> plugin) {
    m_plugins.push_back(std::move(plugin));
}

void PluginManager::setEnabled(const QString& pluginId, bool enabled) {
    IPlugin* plugin = nullptr;
    for (auto& p : m_plugins)
        if (p->id() == pluginId) { plugin = p.get(); break; }
    if (!plugin) return;

    if (enabled && !m_enabled.contains(pluginId)) {
        m_enabled.insert(pluginId);
        injectPlugin(plugin);
        emit pluginsChanged();
    } else if (!enabled && m_enabled.contains(pluginId)) {
        m_enabled.remove(pluginId);
        ejectPlugin(plugin);
        emit pluginsChanged();
    }
}

bool PluginManager::isEnabled(const QString& pluginId) const {
    return m_enabled.contains(pluginId);
}

QVector<IPlugin*> PluginManager::allPlugins() const {
    QVector<IPlugin*> result;
    for (const auto& p : m_plugins) result.push_back(p.get());
    return result;
}

void PluginManager::reloadAll() {
    // Eject all, then re-inject enabled
    for (const auto& p : m_plugins)
        ejectPlugin(p.get());
    for (const auto& p : m_plugins)
        if (m_enabled.contains(p->id()))
            injectPlugin(p.get());
    emit pluginsChanged();
}

void PluginManager::saveState() const {
    QSettings settings;
    settings.beginGroup("plugins");
    for (const auto& p : m_plugins)
        settings.setValue(p->id(), m_enabled.contains(p->id()));
    settings.endGroup();
}

void PluginManager::loadState() {
    QSettings settings;
    settings.beginGroup("plugins");
    for (const auto& p : m_plugins) {
        bool on = settings.value(p->id(), false).toBool();
        if (on) setEnabled(p->id(), true);
    }
    settings.endGroup();
}

// ─────────────────────────────────────────────
//  Private helpers
// ─────────────────────────────────────────────
void PluginManager::injectPlugin(const IPlugin* plugin) {
    auto& reg = FunctionRegistry::instance();

    for (const Folder& f : plugin->createFolders()) {
        bool exists = false;
        for (const Folder& ef : reg.folders())
            if (ef.name == f.name) { exists = true; break; }
        if (!exists) reg.folders().push_back(f);
    }

    for (Function f : plugin->createFunctions()) {
        // Do not inject if id already present
        if (!reg.findById(f.functionId))
            reg.functions().push_back(f);
    }
}

void PluginManager::ejectPlugin(const IPlugin* plugin) {
    auto& reg = FunctionRegistry::instance();
    for (const Function& pf : plugin->createFunctions()) {
        reg.functions().erase(
            std::remove_if(reg.functions().begin(), reg.functions().end(),
                [&](const Function& f){ return f.functionId == pf.functionId; }),
            reg.functions().end());
    }
}