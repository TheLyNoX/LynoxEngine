#pragma once

#include <QString>
#include <QVector>
#include "../core/Node.h"
#include "../core/Connection.h"

struct ViewportState {
    QVector<Node>       nodes;
    QVector<Connection> connections;
    float               zoomFactor = 1.0f;
    QPointF             viewOffset;
};

// ─────────────────────────────────────────────
//  ProjectSerializer  (Single Responsibility)
//
//  Handles all project file I/O.
//  Completely decoupled from UI.
// ─────────────────────────────────────────────
class ProjectSerializer {
public:
    struct Result {
        bool    ok      = false;
        QString errorMsg;
    };

    static Result save(const QString& filePath,
                       const ViewportState& viewport);

    static Result load(const QString& filePath,
                       ViewportState& outViewport);
};