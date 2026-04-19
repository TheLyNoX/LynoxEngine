#include <QApplication>
#include "MainWindow.h"
#include "simulation/FunctionRegistry.h"
#include "plugins/PluginManager.h"
#include "settings/AppSettings.h"
#include "core/Function.h"
#include "core/PinType.h"

Q_DECLARE_METATYPE(Function)

// ─────────────────────────────────────────────
//  Helpers : créer un nœud PACK ou UNPACK
//
//  PACK   : N entrées 1-bit → 1 sortie de type `busType`
//  UNPACK : 1 entrée de type `busType` → N sorties 1-bit
//
//  N = pinBitWidth(busType)
// ─────────────────────────────────────────────
static Function makePackNode(PinType busType) {
    int bits = pinBitWidth(busType);
    Function f(FN_PACK,
               QString("PACK_%1").arg(pinTypeName(busType)),
               QColor(0x6a, 0x0d, 0x91),
               bits,   // N entrées 1-bit
               1,      // 1 sortie bus
               "🛠 Système");

    // Toutes les entrées sont 1-bit
    f.inputPinTypes.fill(PinTypeId::Bit1, bits);
    // La sortie est du type bus
    f.outputPinTypes = {busType};

    // Propager aux nodes internes FN_INPUT/FN_OUTPUT
    f.syncInternalNodePinTypes();
    return f;
}

static Function makeUnpackNode(PinType busType) {
    int bits = pinBitWidth(busType);
    Function f(FN_UNPACK,
               QString("UNPACK_%1").arg(pinTypeName(busType)),
               QColor(0x0d, 0x6a, 0x91),
               1,      // 1 entrée bus
               bits,   // N sorties 1-bit
               "🛠 Système");

    // L'entrée est du type bus
    f.inputPinTypes = {busType};
    // Toutes les sorties sont 1-bit
    f.outputPinTypes.fill(PinTypeId::Bit1, bits);

    f.syncInternalNodePinTypes();
    return f;
}

// ─────────────────────────────────────────────
//  Built-in function initialisation
// ─────────────────────────────────────────────
static void populateBuiltins() {
    auto& reg = FunctionRegistry::instance();
    reg.folders().push_back(Folder{"🛠 Système", ""});
    reg.folders().push_back(Folder{"👤 Fonctions utilisateur", ""});

    reg.functions().push_back(Function(FN_REROUTE,  "REROUTE",  QColor(0x2a,0x2a,0x3e), 1, 1, "🛠 Système"));
    reg.functions().push_back(Function(FN_SWITCH,   "SWITCH",   QColor(0x1c,0x3a,0x28), 0, 1, "🛠 Système"));
    reg.functions().push_back(Function(FN_LAMP,     "LAMP",     QColor(0x2c,0x3e,0x50), 1, 0, "🛠 Système"));
    reg.functions().push_back(Function(FN_CLOCK,    "CLOCK",    QColor(0x1a,0x52,0x76), 0, 1, "🛠 Système"));
    reg.functions().push_back(Function(FN_DELAY,    "DELAY",    QColor(0x44,0x33,0x11), 1, 1, "🛠 Système"));
    reg.functions().push_back(Function(FN_SEG7,     "SEG7",     QColor(0x33,0x33,0x33), 4, 0, "🛠 Système"));
    reg.functions().push_back(Function(FN_REGISTER, "REGISTER", QColor(0x1a,0x3a,0x2a), 2, 1, "🛠 Système"));
    reg.functions().push_back(Function(FN_NOT,  "NOT",  QColor(0x7b,0x24,0x1c), 1, 1, "🛠 Système"));
    reg.functions().push_back(Function(FN_AND,  "AND",  QColor(0x1a,0x52,0x6b), 2, 1, "🛠 Système"));
    reg.functions().push_back(Function(FN_OR,   "OR",   QColor(0x1a,0x52,0x6b), 2, 1, "🛠 Système"));

    // ── Nœuds de conversion de type ─────────────────────────────────────
    // PACK/UNPACK pour chaque type bus prédéfini (8, 16, 32-bit)
    // + les types custom chargés dans PinTypeRegistry
    auto addPackUnpack = [&](PinType t) {
        reg.functions().push_back(makePackNode(t));
        reg.functions().push_back(makeUnpackNode(t));
    };

    addPackUnpack(PinTypeId::Bit8);
    addPackUnpack(PinTypeId::Bit16);
    addPackUnpack(PinTypeId::Bit32);

    // Ajouter les PACK/UNPACK pour les types custom déjà persistés
    for (const PinTypeDef& d : PinTypeRegistry::instance().all()) {
        if (!d.builtin) {
            addPackUnpack(d.id);
        }
    }
}

void resetBuiltinFunctions() {
    FunctionRegistry::instance().clear();
    populateBuiltins();
    PluginManager::instance().reloadAll();
}

// ─────────────────────────────────────────────
//  Plugin registration
// ─────────────────────────────────────────────
static void registerPlugins() {
    // Example (commented out until you create a plugin):
    // #include "plugins/StarterContent/StarterContentPlugin.h"
    // PluginManager::instance().registerPlugin(std::make_unique<StarterContentPlugin>());
}

// ─────────────────────────────────────────────
//  main
// ─────────────────────────────────────────────
int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("UltimateCreator");
    app.setOrganizationName("UltimateCreator");

    qRegisterMetaType<Function>("Function");

    // 1. Load user settings (inclut les types de pins custom)
    AppSettings::instance().load();

    // 2. Populate built-in nodes (après le chargement des types custom)
    populateBuiltins();

    // 3. Register and restore plugins
    registerPlugins();
    PluginManager::instance().loadState();

    MainWindow w;
    w.show();
    return app.exec();
}
