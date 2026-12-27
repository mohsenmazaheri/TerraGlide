// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "DemoOptions.h"
#include "MainWindow.h"
#include "terraglide/i18n/LanguageManager.h"
#include "terraglide/ui/FlightControlPanel.h"
#include "terraglide/ui/JoystickWidget.h"
#include "terraglide/ui/MapSimWidget.h"
#include "terraglide/ui/Theme.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QTimer>

namespace {

/// GDAL and PROJ need their data folders (reprojection of the UTM imagery). Installed builds ship them
/// next to the executable; developer runs get them from tools/dev.sh.
void useBundledGeoData(const QString& appDir)
{
    const auto useIfPresent = [&appDir](const char* variable, const QString& relative) {
        if (!qEnvironmentVariableIsEmpty(variable))
            return;
        for (const QString& base : {appDir, appDir + QStringLiteral("/..")}) {
            const QString candidate = QDir::cleanPath(base + QLatin1Char('/') + relative);
            if (QFileInfo(candidate).isDir()) {
                qputenv(variable, QDir::toNativeSeparators(candidate).toUtf8());
                return;
            }
        }
    };
    useIfPresent("PROJ_DATA", QStringLiteral("share/proj"));
    useIfPresent("GDAL_DATA", QStringLiteral("share/gdal"));
}

} // namespace

// Laptops with two graphics chips: ask the NVIDIA and AMD drivers for the fast one.
#ifdef _WIN32
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

int main(int argc, char* argv[])
{
    using namespace TerraGlide;
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("TerraGlide"));
    QApplication::setApplicationName(QStringLiteral("Paraglider Simulator"));
    QApplication::setApplicationVersion(QStringLiteral(TG_VERSION));
    useBundledGeoData(QApplication::applicationDirPath());
    Theme::apply(app);
    const auto options =
        Demo::DemoOptions::parse(QApplication::arguments(), QApplication::applicationDirPath());

    QSettings settings;
    const auto choose = [&settings](const QString& option, const QString& key) {
        return option.isEmpty() ? settings.value(key).toString() : option;
    };
    LanguageManager languages;
    languages.setLanguage(LanguageManager::fromCode(choose(options.language, QStringLiteral("language"))));

    Demo::MainWindow window(languages);
    window.loadMaps(options.dataRoot, MapStore::defaultRoot());
    if (!window.showMap(choose(options.map, QStringLiteral("map"))) && !window.mapIds().isEmpty())
        window.showMap(window.mapIds().constFirst());
    if (options.camera)
        window.mapSim()->controller().setCameraMode(*options.camera);
    window.controls()->joystick()->setValue(options.stick);

    if (options.screenshotFile.isEmpty()) { // screenshots must not change what the user chose last
        QObject::connect(&languages, &LanguageManager::languageChanged, &app, [&settings](Language language) {
            settings.setValue(QStringLiteral("language"), LanguageManager::code(language));
        });
        QObject::connect(&window, &Demo::MainWindow::mapChanged, &app,
                         [&settings](const QString& id) { settings.setValue(QStringLiteral("map"), id); });
    } else {
        QTimer::singleShot(options.screenshotDelaySeconds * 1000, &window,
                           [&window, file = options.screenshotFile] {
                               QCoreApplication::exit(window.grab().save(file) ? 0 : 1);
                           });
    }
    window.showMaximized();
    window.mapSim()->controller().start();
    return QApplication::exec();
}
