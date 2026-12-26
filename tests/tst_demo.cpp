// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "DemoOptions.h"
#include "GoToDialog.h"
#include "MainWindow.h"

#include "terraglide/geocore/Geodesy.h"
#include "terraglide/ui/MapSimWidget.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QSignalSpy>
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
            QStringLiteral("demo --map yerevan --data /maps --lang hy --camera pilot --stick 0.5,-0.25 "
                           "--screenshot shot.png --screenshot-delay 30 --unknown")
                .split(QLatin1Char(' ')),
            QDir::currentPath());
        QCOMPARE(options.map, QStringLiteral("yerevan"));
        QCOMPARE(options.dataRoot, QStringLiteral("/maps"));
        QCOMPARE(options.language, QStringLiteral("hy"));
        QCOMPARE(options.camera, std::optional(CameraMode::Pilot));
        QCOMPARE(options.stick, QPointF(0.5, -0.25));
        QCOMPARE(options.screenshotFile, QStringLiteral("shot.png"));
        QCOMPARE(options.screenshotDelaySeconds, 30);
    }

    void ignoresBadOptions()
    {
        const DemoOptions options = DemoOptions::parse(
            QStringLiteral("demo --camera sideways --stick much --screenshot-delay soon").split(QLatin1Char(' ')),
            QDir::currentPath());
        QVERIFY(!options.camera);
        QVERIFY(options.stick.isNull());
        QCOMPARE(options.screenshotDelaySeconds, 15);
        QVERIFY(options.map.isEmpty() && options.language.isEmpty());
        QVERIFY(!options.dataRoot.isEmpty());
    }

    void findsTheDataRoot()
    {
        qunsetenv("TG_DATA_DIR");
        QTemporaryDir repository; // <repository>/data/demo-x and the program in <repository>/build/dev
        QVERIFY(QDir(repository.path()).mkpath(QStringLiteral("data/demo-x")));
        QVERIFY(QDir(repository.path()).mkpath(QStringLiteral("build/dev/data"))); // empty: not the maps
        const QString program = repository.filePath(QStringLiteral("build/dev"));
        QCOMPARE(DemoOptions::defaultDataRoot(program), QDir::cleanPath(repository.filePath(QStringLiteral("data"))));

        QVERIFY(QDir(program).mkpath(QStringLiteral("data/demo-x"))); // maps next to the program win
        QCOMPARE(DemoOptions::defaultDataRoot(program), QDir::cleanPath(program + QStringLiteral("/data")));

        QTemporaryDir chosen;
        qputenv("TG_DATA_DIR", chosen.path().toUtf8());
        QCOMPARE(DemoOptions::defaultDataRoot(program), QDir::cleanPath(chosen.path()));
        qputenv("TG_DATA_DIR", "/does/not/exist");
        QCOMPARE(DemoOptions::defaultDataRoot(program), QDir::cleanPath(program + QStringLiteral("/data")));
        qunsetenv("TG_DATA_DIR");
    }

    void offersBothMaps()
    {
        LanguageManager languages;
        MainWindow window(languages);
        QTemporaryDir emptyRoot;
        window.loadMaps(emptyRoot.path());
        QCOMPARE(window.mapIds(), QStringList({QStringLiteral("yerevan"), QStringLiteral("tehran")}));
        QSignalSpy spy(&window, &MainWindow::mapChanged);
        QVERIFY(window.showMap(QStringLiteral("tehran")));
        QCOMPARE(window.currentMap(), QStringLiteral("tehran"));
        QVERIFY(window.mapSim()->catalog()->bounds().contains(window.mapSim()->state().position));
        QVERIFY(window.statusText().contains(QStringLiteral("not found"))); // no map files in the empty folder
        QVERIFY(window.showMap(QStringLiteral("yerevan")));
        QVERIFY(window.mapSim()->state().position.latitudeDeg > 39.0);
        QVERIFY(!window.showMap(QStringLiteral("atlantis")));
        QCOMPARE(spy.count(), 2);
    }

    void startsAtTheLandmarks()
    {
        LanguageManager languages;
        MainWindow window(languages);
        window.loadMaps(QDir::tempPath());
        for (const auto& [map, landmark] : {std::pair{"yerevan", GeoPoint{40.1915, 44.5156, 0.0}},    // the Cascade
                                            std::pair{"tehran", GeoPoint{35.7447, 51.3753, 0.0}}}) { // Milad Tower
            QVERIFY(window.showMap(QLatin1String(map)));
            GeoPoint start = window.mapSim()->state().position;
            start.altitudeM = 0.0;
            QVERIFY(Wgs84::chordDistanceM(start, landmark) < 900.0);
        }
    }

    void translatesTheWindow()
    {
        LanguageManager languages;
        MainWindow window(languages);
        window.loadMaps(QDir::tempPath());
        const auto* maps = window.findChild<QComboBox*>();
        QCOMPARE(window.windowTitle(), QStringLiteral("Paraglider Simulator"));
        QCOMPARE(window.windowIcon().availableSizes().size(), 4);
        QVERIFY(languages.setLanguage(Language::Armenian));
        QCoreApplication::processEvents();
        QCOMPARE(window.windowTitle(), QStringLiteral("Պարապլանի սիմուլյատոր"));
        QCOMPARE(maps->itemText(0), QStringLiteral("Երևան"));
        QVERIFY(languages.setLanguage(Language::Persian));
        QCoreApplication::processEvents();
        QCOMPARE(window.windowTitle(), QStringLiteral("شبیه‌ساز پاراگلایدر"));
        QCOMPARE(maps->itemText(0), QStringLiteral("ایروان"));
        QCOMPARE(window.layoutDirection(), Qt::RightToLeft);
        QVERIFY(languages.setLanguage(Language::English));
        QCoreApplication::processEvents();
        QCOMPARE(maps->itemText(1), QStringLiteral("Tehran"));
    }

    void asksForAPositionInsideTheMap()
    {
        const GeoBounds bounds{44.28, 40.02, 44.76, 40.36};
        GoToDialog dialog(bounds, {40.2, 44.5, 1800.0});
        QCOMPARE(dialog.position(), GeoPoint({40.2, 44.5, 1800.0}));
        dialog.findChildren<QDoubleSpinBox*>().constFirst()->setValue(80.0);
        QVERIFY(bounds.contains(dialog.position())); // cannot leave the map
    }
};

QTEST_MAIN(TestDemo)
#include "tst_demo.moc"
