QT += core gui widgets

CONFIG += c++17

TARGET   = LynoxEngine
TEMPLATE = app

RC_ICONS = lynox.ico

RESOURCES += resources.qrc

SOURCES += \
    main.cpp \
    MainWindow.cpp \
    core/Function.cpp \
    core/Node.cpp \
    core/PinTypeRegistry.cpp \
    simulation/FunctionRegistry.cpp \
    simulation/SignalPropagator.cpp \
    simulation/LutCache.cpp \
    plugins/PluginManager.cpp \
    settings/AppSettings.cpp \
    settings/SettingsDialog.cpp \
    serialization/ProjectSerializer.cpp \
    ui/dialogs/FunctionEditDialog.cpp \
    ui/dialogs/PluginManagerDialog.cpp \
    ui/widgets/GridWidget.cpp \
    ui/widgets/CanvasRenderer.cpp \
    ui/widgets/QuickPlacePopup.cpp \
    ui/widgets/FunctionListWidget.cpp \
    ui/widgets/FunctionTreeWidget.cpp

HEADERS += \
    MainWindow.h \
    Theme.h \
    core/Function.h \
    core/PinType.h \
    core/Node.h \
    core/Connection.h \
    core/Constants.h \
    simulation/FunctionRegistry.h \
    simulation/SignalPropagator.h \
    simulation/LutCache.h \
    plugins/IPlugin.h \
    plugins/PluginManager.h \
    settings/AppSettings.h \
    settings/SettingsDialog.h \
    serialization/ProjectSerializer.h \
    ui/dialogs/FunctionEditDialog.h \
    ui/dialogs/PluginManagerDialog.h \
    ui/widgets/GridWidget.h \
    ui/widgets/CanvasRenderer.h \
    ui/widgets/QuickPlacePopup.h \
    ui/widgets/FunctionListWidget.h \
    ui/widgets/FunctionTreeWidget.h