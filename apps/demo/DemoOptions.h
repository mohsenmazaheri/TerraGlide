// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QString>
#include <QStringList>

namespace TerraGlide::Demo {

/// Command-line options of the demo:
///   --catalog <file>   data catalog (default: the embedded Tehran demo catalog)
///   --data <dir>       data root the catalog paths are relative to
///                      (default: $TG_DATA_DIR, else <app dir>/data, else ./data)
///   --lang <en|fa>     start language (default: the last one used)
struct DemoOptions
{
    QString catalogFile = QStringLiteral(":/catalogs/demo-tehran.json");
    QString dataRoot;
    QString language;

    /// Parses `arguments` (argv including the program name). Unknown options are ignored.
    static DemoOptions parse(const QStringList& arguments, const QString& applicationDir);

    /// The first existing candidate of $TG_DATA_DIR, <applicationDir>/data, ./data (or ./data if none exist).
    static QString defaultDataRoot(const QString& applicationDir);
};

} // namespace TerraGlide::Demo
