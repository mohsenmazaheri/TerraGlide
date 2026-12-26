// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "DemoOptions.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>

namespace TerraGlide::Demo {

namespace {

std::optional<CameraMode> cameraFrom(const QString& text)
{
    if (text == QLatin1String("behind"))
        return CameraMode::Fly;
    if (text == QLatin1String("pilot"))
        return CameraMode::Pilot;
    if (text == QLatin1String("orbit"))
        return CameraMode::Orbit;
    if (text == QLatin1String("above"))
        return CameraMode::TopDown;
    return std::nullopt;
}

} // namespace

DemoOptions DemoOptions::parse(const QStringList& arguments, const QString& applicationDir)
{
    QCommandLineParser parser;
    const auto option = [&parser](const char* name) {
        const QCommandLineOption result(QString::fromLatin1(name), QString(), QStringLiteral("value"));
        parser.addOption(result);
        return result;
    };
    const auto map = option("map");
    const auto data = option("data");
    const auto lang = option("lang");
    const auto camera = option("camera");
    const auto stick = option("stick");
    const auto screenshot = option("screenshot");
    const auto screenshotDelay = option("screenshot-delay");
    (void)parser.parse(arguments); // tolerant: unknown options are ignored

    DemoOptions options;
    options.map = parser.value(map);
    options.dataRoot = parser.isSet(data) ? parser.value(data) : defaultDataRoot(applicationDir);
    options.language = parser.value(lang);
    options.camera = cameraFrom(parser.value(camera));
    if (const QStringList axes = parser.value(stick).split(QLatin1Char(',')); axes.size() == 2)
        options.stick = {axes[0].toDouble(), axes[1].toDouble()};
    options.screenshotFile = parser.value(screenshot);
    bool ok = false;
    const int delay = parser.value(screenshotDelay).toInt(&ok);
    if (ok && delay >= 0)
        options.screenshotDelaySeconds = delay;
    return options;
}

QString DemoOptions::defaultDataRoot(const QString& applicationDir)
{
    constexpr int LevelsUp = 4;
    const QString fromEnv = qEnvironmentVariable("TG_DATA_DIR");
    if (!fromEnv.isEmpty() && QFileInfo(fromEnv).isDir())
        return QDir::cleanPath(QFileInfo(fromEnv).absoluteFilePath());

    QStringList places;
    QString folder = applicationDir;
    for (int level = 0; level <= LevelsUp; ++level) {
        places.append(folder);
        folder = QDir::cleanPath(folder + QStringLiteral("/.."));
    }
    places.append(QDir::currentPath());
    for (const QString& place : std::as_const(places)) {
        const QDir data(QDir(place).filePath(QStringLiteral("data")));
        if (data.exists() && !data.entryList({QStringLiteral("demo-*")}, QDir::Dirs).isEmpty())
            return QDir::cleanPath(data.absolutePath());
    }
    return QDir::cleanPath(QDir(applicationDir).filePath(QStringLiteral("data")));
}

} // namespace TerraGlide::Demo
