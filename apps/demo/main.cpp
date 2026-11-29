// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "DemoOptions.h"
#include "MainWindow.h"

#include "terraglide/i18n/LanguageManager.h"

#include <QApplication>
#include <QSettings>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("TerraGlide"));
    QApplication::setApplicationName(QStringLiteral("TerraGlide Demo"));
    QApplication::setApplicationVersion(QStringLiteral(TG_VERSION));

    using namespace TerraGlide;
    const auto options = Demo::DemoOptions::parse(QApplication::arguments(), QApplication::applicationDirPath());

    QSettings settings;
    LanguageManager languages;
    const QString startLanguage =
        options.language.isEmpty() ? settings.value(QStringLiteral("language")).toString() : options.language;
    languages.setLanguage(LanguageManager::fromCode(startLanguage));
    QObject::connect(&languages, &LanguageManager::languageChanged, &app, [&settings](Language language) {
        settings.setValue(QStringLiteral("language"), LanguageManager::code(language));
    });

    Demo::MainWindow window(languages);
    window.openCatalog(options.catalogFile, options.dataRoot);
    window.show();
    return QApplication::exec();
}
