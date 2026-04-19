#pragma once

#include <QObject>
#include <QVector>
#include <QSet>
#include <QString>
#include <memory>
#include <vector> // Ajouté pour std::vector
#include "IPlugin.h"

// ─────────────────────────────────────────────
//  PluginManager  (Controller / Singleton)
// ─────────────────────────────────────────────
class PluginManager : public QObject {
    Q_OBJECT
public:
    static PluginManager& instance();

    void registerPlugin(std::unique_ptr<IPlugin> plugin);

    void setEnabled(const QString& pluginId, bool enabled);
    bool isEnabled(const QString& pluginId) const;

    // On garde QVector ici pour la compatibilité avec le reste du projet,
    // mais on retourne des pointeurs nus (IPlugin*) pour ne pas copier les unique_ptr.
    QVector<IPlugin*> allPlugins() const;

    void reloadAll();
    void saveState() const;
    void loadState();

signals:
    void pluginsChanged();

private:
    PluginManager() = default;

    void injectPlugin(const IPlugin* plugin);
    void ejectPlugin(const IPlugin* plugin);

    std::vector<std::unique_ptr<IPlugin>> m_plugins;
    QSet<QString>                         m_enabled;
};