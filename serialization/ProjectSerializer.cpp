#include "ProjectSerializer.h"
#include "../simulation/FunctionRegistry.h"
#include <QFile>
#include <QDataStream>

static constexpr quint32 FILE_MAGIC   = 0x4C53494D; // "LSIM"
static constexpr quint32 FILE_VERSION = 3;

ProjectSerializer::Result ProjectSerializer::save(const QString& filePath,
                                                   const ViewportState& viewport)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly))
        return { false, "Impossible d'écrire dans le fichier : " + filePath };

    QDataStream out(&file);
    out.setVersion(QDataStream::Qt_6_0);

    out << FILE_MAGIC << FILE_VERSION;

    // Folders
    const auto& folders = FunctionRegistry::instance().folders();
    out << quint32(folders.size());
    for (const Folder& f : folders)
        out << f.name << f.parentFolder << f.index << f.description;

    // Functions
    const auto& funcs = FunctionRegistry::instance().functions();
    out << quint32(funcs.size());
    for (const Function& f : funcs) out << f;

    // Viewport
    out << quint32(viewport.nodes.size());
    for (const Node& n : viewport.nodes) out << n;
    out << quint32(viewport.connections.size());
    for (const Connection& c : viewport.connections) out << c;
    out << viewport.zoomFactor << viewport.viewOffset;

    return { true, {} };
}

ProjectSerializer::Result ProjectSerializer::load(const QString& filePath,
                                                   ViewportState& outViewport)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return { false, "Impossible d'ouvrir le fichier : " + filePath };

    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_0);

    // Support old format (no magic header) and new format
    quint32 firstWord;
    in >> firstWord;

    bool newFormat = (firstWord == FILE_MAGIC);
    if (newFormat) {
        quint32 version;
        in >> version;
        // Future version checks here
    }
    // If not new format, firstWord is the folder count (old format)

    auto& reg = FunctionRegistry::instance();
    reg.clear();

    quint32 count = newFormat ? 0 : firstWord;
    if (newFormat) in >> count;

    for (quint32 i = 0; i < count; ++i) {
        Folder f;
        in >> f.name >> f.parentFolder >> f.index;
        if (newFormat) in >> f.description;
        reg.folders().push_back(f);
    }

    in >> count;
    for (quint32 i = 0; i < count; ++i) {
        Function f; in >> f; reg.functions().push_back(f);
    }

    outViewport.nodes.clear();
    outViewport.connections.clear();

    in >> count;
    for (quint32 i = 0; i < count; ++i) { Node n; in >> n; outViewport.nodes.append(n); }
    in >> count;
    for (quint32 i = 0; i < count; ++i) { Connection c; in >> c; outViewport.connections.append(c); }
    in >> outViewport.zoomFactor >> outViewport.viewOffset;

    return { true, {} };
}