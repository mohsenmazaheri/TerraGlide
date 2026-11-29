// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "DemoOptions.h"
#include "MainWindow.h"

#include "terraglide/ui/MapSimWidget.h"

#include <QApplication>
#include <QDir>
#include <QTemporaryDir>
#include <QTest>

using namespace TerraGlide;
using namespace TerraGlide::Demo;

class TestDemo : public QObject
{
    Q_OBJECT

private slots:
    void parsesOptions()
    {
        const DemoOptions options = DemoOptions::parse(
            {QStringLiteral("demo"), QStringLiteral("--catalog"), QStringLiteral("c.json"), QStringLiteral("--data"),
             QStringLiteral("/maps"), QStringLiteral("--lang"), QStringLiteral("fa"), QStringLiteral("--unknown")},
            QDir::currentPath());
        QCOMPARE(options.catalogFile, QStringLiteral("c.json"));
        QCOMPARE(options.dataRoot, QStringLiteral("/maps"));
        QCOMPARE(options.language, QStringLiteral("fa"));
    }

    void usesDefaults()
    {
        const DemoOptions options = DemoOptions::parse({QStringLiteral("demo")}, QDir::currentPath());
        QCOMPARE(options.catalogFile, QStringLiteral(":/catalogs/demo-tehran.json"));
        QVERIFY(!options.dataRoot.isEmpty());
        QVERIFY(options.language.isEmpty());
    }

    void findsTheDataRoot()
    {
        QTemporaryDir appDir;
        QVERIFY(QDir(appDir.path()).mkdir(QStringLiteral("data")));
        qputenv("TG_DATA_DIR", QByteArray());
        QCOMPARE(DemoOptions::defaultDataRoot(appDir.path()), QDir::cleanPath(appDir.filePath(QStringLiteral("data"))));

        QTemporaryDir envDir;
        qputenv("TG_DATA_DIR", envDir.path().toUtf8());
        QCOMPARE(DemoOptions::defaultDataRoot(appDir.path()), QDir::cleanPath(envDir.path()));
        qunsetenv("TG_DATA_DIR");
    }

    void opensTheDemoCatalog()
    {
        LanguageManager languages;
        MainWindow window(languages);
        QTemporaryDir emptyRoot;
        QVERIFY(window.openCatalog(QStringLiteral(TG_SOURCE_DIR "/resources/catalogs/demo-tehran.json"), emptyRoot.path()));
        QCOMPARE(window.mapSim()->catalog()->name(), QStringLiteral("Tehran demo"));
        QVERIFY(window.statusText().contains(QStringLiteral("not found"))); // no data files in the temp dir
    }

    void reportsABrokenCatalog()
    {
        LanguageManager languages;
        MainWindow window(languages);
        QVERIFY(!window.openCatalog(QStringLiteral("missing.json"), QDir::currentPath()));
        QVERIFY(window.statusText().contains(QStringLiteral("Cannot load")));
    }

    void retranslatesTheWindow()
    {
        LanguageManager languages;
        MainWindow window(languages);
        QCOMPARE(window.windowTitle(), QStringLiteral("TerraGlide Demo"));
        QVERIFY(languages.setLanguage(Language::Persian));
        QCoreApplication::processEvents();
        QCOMPARE(window.windowTitle(), QStringLiteral("دموی TerraGlide"));
        QCOMPARE(window.layoutDirection(), Qt::RightToLeft);
        QVERIFY(languages.setLanguage(Language::English));
        QCoreApplication::processEvents();
        QCOMPARE(window.windowTitle(), QStringLiteral("TerraGlide Demo"));
    }
};

QTEST_MAIN(TestDemo)
#include "tst_demo.moc"
