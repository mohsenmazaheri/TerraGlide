// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "DemoOptions.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>

namespace TerraGlide::Demo {

DemoOptions DemoOptions::parse(const QStringList& arguments, const QString& applicationDir)
{
    QCommandLineParser parser;
    const QCommandLineOption catalog(QStringLiteral("catalog"), QString(), QStringLiteral("file"));
    const QCommandLineOption data(QStringLiteral("data"), QString(), QStringLiteral("dir"));
    const QCommandLineOption lang(QStringLiteral("lang"), QString(), QStringLiteral("code"));
    parser.addOptions({catalog, data, lang});
    (void)parser.parse(arguments); // tolerant: unknown options are ignored

    DemoOptions options;
    if (parser.isSet(catalog))
        options.catalogFile = parser.value(catalog);
    options.dataRoot = parser.isSet(data) ? parser.value(data) : defaultDataRoot(applicationDir);
    options.language = parser.value(lang);
    return options;
}

QString DemoOptions::defaultDataRoot(const QString& applicationDir)
{
    const QString fromEnv = qEnvironmentVariable("TG_DATA_DIR");
    const QStringList candidates{fromEnv, QDir(applicationDir).filePath(QStringLiteral("data")),
                                 QDir::current().filePath(QStringLiteral("data"))};
    for (const QString& candidate : candidates) {
        if (!candidate.isEmpty() && QFileInfo(candidate).isDir())
            return QDir::cleanPath(QFileInfo(candidate).absoluteFilePath());
    }
    return QDir::cleanPath(QDir::current().filePath(QStringLiteral("data")));
}

} // namespace TerraGlide::Demo
