#pragma once

#include <QString>
#include <QVector>
#include "../core/Function.h"
#include "../core/Node.h"

// ─────────────────────────────────────────────
//  IPlugin  (Open/Closed Principle)
//
//  Base interface for all plugins.
//  A plugin provides a set of Functions and Folders.
//
//  To create a plugin:
//    1. Subclass IPlugin in a .h/.cpp pair
//    2. Override id(), displayName(), description(), version()
//    3. Override createFunctions() to return your nodes
//    4. Register it with PluginManager::instance().registerPlugin()
//
//  Example:
//    class MyPlugin : public IPlugin {
//    public:
//        QString id()          const override { return "my_plugin"; }
//        QString displayName() const override { return "My Plugin"; }
//        QString description() const override { return "Adds cool stuff"; }
//        QString version()     const override { return "1.0"; }
//        QVector<Function> createFunctions() const override { ... }
//    };
// ─────────────────────────────────────────────
class IPlugin {
public:
    virtual ~IPlugin() = default;

    // Unique stable identifier (used for enable/disable persistence)
    virtual QString id()          const = 0;
    virtual QString displayName() const = 0;
    virtual QString description() const = 0;
    virtual QString version()     const = 0;

    // Functions (nodes) provided by this plugin.
    // Each Function's functionId must be >= FN_USER_BASE.
    // Use a high, unique range to avoid collisions across plugins.
    virtual QVector<Function> createFunctions() const = 0;

    // Optional: folder structure for the sidebar
    virtual QVector<Folder> createFolders() const { return {}; }
};