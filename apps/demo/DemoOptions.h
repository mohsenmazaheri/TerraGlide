// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/sim/SimulationState.h"

#include <QPointF>
#include <QString>
#include <QStringList>

#include <optional>

namespace TerraGlide::Demo {

/// Command-line options of the demo:
///   --map <tehran|yerevan>   start map (default: the last one used)
///   --data <dir>             folder with the map files (default: $TG_DATA_DIR, else <app dir>/data, else ./data)
///   --lang <en|hy|fa>        start language (default: the last one used)
///   --camera <behind|pilot|orbit|above>
///   --stick <x,y>            holds the joystick, each from -1 to 1 (for screenshots)
///   --screenshot <file>      saves the window after --screenshot-delay seconds (default 15) and quits
struct DemoOptions
{
    QString map;
    QString dataRoot;
    QString language;
    std::optional<CameraMode> camera;
    QPointF stick;
    QString screenshotFile;
    int screenshotDelaySeconds = 15;

    /// Parses `arguments` (argv including the program name). Unknown options and values are ignored.
    static DemoOptions parse(const QStringList& arguments, const QString& applicationDir);

    /// The first existing candidate of $TG_DATA_DIR, <applicationDir>/data, ./data (or ./data if none exist).
    static QString defaultDataRoot(const QString& applicationDir);
};

} // namespace TerraGlide::Demo
