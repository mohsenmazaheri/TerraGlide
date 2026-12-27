// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "AddMapDialog.h"
#include "DemoOptions.h"
#include "DownloadDialog.h"
#include "GoToDialog.h"
#include "MainWindow.h"
#include "ManageMapsDialog.h"
#include "terraglide/geocore/Geodesy.h"
#include "terraglide/ui/MapSimWidget.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace TerraGlide;
using namespace TerraGlide::Demo;

namespace {

/// A downloaded map with a file of `bytes`.
void addDownloadedMap(const QString& root, const QString& id, const QString& name, int bytes)
{
    const QDir folder(root + QLatin1Char('/') + id);
    QVERIFY(QDir().mkpath(folder.path()));
    QFile tiles(folder.filePath(QStringLiteral("basemap.mbtiles")));
    QVERIFY(tiles.open(QIODevice::WriteOnly) && tiles.write(QByteArray(bytes, 'x')) == bytes);
    QFile catalog(folder.filePath(QStringLiteral("catalog.json")));
    QVERIFY(catalog.open(QIODevice::WriteOnly));
    catalog.write(
        QStringLiteral(
            R"({"version": 1, "name": "%1", "bounds": [52.4, 29.5, 52.7, 29.8], "home": {"lat": 29.6, "lon": 52.5, "alt": 1700},
        "layers": [{"id": "basemap", "kind": "vectorTiles", "path": "basemap.mbtiles", "attribution": "OSM"}]})")
            .arg(name)
            .toUtf8());
}

/// The files of Tehran, which the published program does not have; empty ones are enough here.
void addTehran(const QString& dataRoot)
{
    const QDir dir(dataRoot + QStringLiteral("/demo-tehran"));
    dir.mkpath(QStringLiteral("."));
    for (const char* name : {"dem.tif", "dem_context.tif", "imagery.tif", "imagery_context.tif",
                             "basemap.mbtiles", "buildings.mbtiles"}) {
        QFile file(dir.filePath(QLatin1String(name)));
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
}

QPushButton* buttonWith(const QWidget& parent, const QString& text)
{
    for (auto* button : parent.findChildren<QPushButton*>()) {
        if (button->text() == text)
            return button;
    }
    return nullptr;
}

} // namespace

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
        const DemoOptions options =
            DemoOptions::parse(QStringLiteral("demo --camera sideways --stick much --screenshot-delay soon")
                                   .split(QLatin1Char(' ')),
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
        QCOMPARE(DemoOptions::defaultDataRoot(program),
                 QDir::cleanPath(repository.filePath(QStringLiteral("data"))));

        QVERIFY(QDir(program).mkpath(QStringLiteral("data/demo-x"))); // maps next to the program win
        QCOMPARE(DemoOptions::defaultDataRoot(program), QDir::cleanPath(program + QStringLiteral("/data")));

        QTemporaryDir chosen;
        qputenv("TG_DATA_DIR", chosen.path().toUtf8());
        QCOMPARE(DemoOptions::defaultDataRoot(program), QDir::cleanPath(chosen.path()));
        qputenv("TG_DATA_DIR", "/does/not/exist");
        QCOMPARE(DemoOptions::defaultDataRoot(program), QDir::cleanPath(program + QStringLiteral("/data")));
        qunsetenv("TG_DATA_DIR");
    }

    void offersTheMapsThatAreThere()
    {
        LanguageManager languages;
        MainWindow window(languages);
        QTemporaryDir emptyRoot;
        window.loadMaps(emptyRoot.path());
        QCOMPARE(window.mapIds(), QStringList(QStringLiteral("yerevan"))); // as in the published program
        QVERIFY(window.showMap(QStringLiteral("yerevan")));
        QVERIFY(
            window.statusText().contains(QStringLiteral("not found"))); // no map files in the empty folder
        addTehran(emptyRoot.path());
        window.loadMaps(emptyRoot.path());
        QCOMPARE(window.mapIds(), QStringList({QStringLiteral("yerevan"), QStringLiteral("tehran")}));
        QSignalSpy spy(&window, &MainWindow::mapChanged);
        QVERIFY(window.showMap(QStringLiteral("tehran")));
        QCOMPARE(window.currentMap(), QStringLiteral("tehran"));
        QVERIFY(window.mapSim()->catalog()->bounds().contains(window.mapSim()->state().position));
        QVERIFY(window.showMap(QStringLiteral("yerevan")));
        QVERIFY(window.mapSim()->state().position.latitudeDeg > 39.0);
        QVERIFY(!window.showMap(QStringLiteral("atlantis")));
        QCOMPARE(spy.count(), 2);
    }

    void startsAtTheLandmarks()
    {
        LanguageManager languages;
        MainWindow window(languages);
        QTemporaryDir data;
        addTehran(data.path());
        window.loadMaps(data.path());
        for (const auto& [map, landmark] :
             {std::pair{"yerevan", GeoPoint{40.1915, 44.5156, 0.0}},   // the Cascade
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
        QTemporaryDir data;
        addTehran(data.path());
        window.loadMaps(data.path());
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

    void listsAndRemovesDownloadedMaps()
    {
        QTemporaryDir downloads;
        QTemporaryDir ai;
        qputenv("TG_AI_DIR", ai.path().toUtf8());
        addDownloadedMap(downloads.path(), QStringLiteral("shiraz"), QStringLiteral("Shiraz"), 3000000);
        addDownloadedMap(downloads.path(), QStringLiteral("rasht"), QStringLiteral("Rasht"), 5000000);
        LanguageManager languages;
        MainWindow window(languages);
        QVERIFY(!window.manageMaps()); // no folder for downloads yet
        window.loadMaps(QDir::tempPath(), downloads.path());
        QCOMPARE(window.mapIds().size(), 3);
        QVERIFY(window.showMap(QStringLiteral("shiraz")));

        ManageMapsDialog* dialog = window.manageMaps();
        QVERIFY(dialog);
        auto* list = dialog->findChild<QListWidget*>();
        QCOMPARE(list->count(), 2); // Yerevan cannot be removed
        auto* remove = buttonWith(*dialog, QStringLiteral("Remove…"));
        QVERIFY(remove && !remove->isEnabled());
        for (int row = 0; row < list->count(); ++row) {
            if (list->item(row)->text().startsWith(QStringLiteral("Shiraz"))) {
                QVERIFY(list->item(row)->text().contains(QStringLiteral("3 MB")));
                list->item(row)->setCheckState(Qt::Checked);
            }
        }
        QVERIFY(remove->isEnabled());

        remove->click(); // asks first
        auto* question = dialog->findChild<QMessageBox*>();
        QVERIFY(question && question->text().contains(QStringLiteral("Shiraz")) &&
                !question->text().contains(QStringLiteral("Rasht")));
        buttonWith(*question, QStringLiteral("Cancel"))->click();
        QVERIFY(QFile::exists(downloads.filePath(QStringLiteral("shiraz/basemap.mbtiles"))));
        QTRY_VERIFY(!dialog->findChild<QMessageBox*>());

        remove->click();
        question = dialog->findChild<QMessageBox*>();
        QVERIFY(question);
        buttonWith(*question, QStringLiteral("Remove"))->click();
        QTRY_VERIFY(!QFile::exists(downloads.filePath(QStringLiteral("shiraz"))));
        QVERIFY(QFile::exists(downloads.filePath(QStringLiteral("rasht/basemap.mbtiles"))));
        QCOMPARE(window.mapIds(), QStringList({QStringLiteral("yerevan"), QStringLiteral("rasht")}));
        QCOMPARE(window.currentMap(), QStringLiteral("yerevan")); // the open map was the removed one
        QCOMPARE(list->count(), 1);
        qunsetenv("TG_AI_DIR");
    }

    void asksBeforeDownloading()
    {
        MapPlan plan;
        plan.area.name = QStringLiteral("Isfahan");
        plan.basemapBytes = 11'000'000;
        plan.elevationBytes = 12'000'000;
        plan.imageryBytes = 94'000'000;
        plan.buildingsBytes = 3'000'000;
        plan.bounds = {51.4, 32.4, 51.8, 32.8};
        plan.region = {51.1, 32.1, 52.1, 33.1};
        const auto shows = [](const QDialog& dialog, const QString& text) {
            for (const auto* label : dialog.findChildren<QLabel*>()) {
                if (label->text().contains(text))
                    return true;
            }
            return false;
        };
        DownloadDialog dialog(plan, 50'000'000'000);
        QVERIFY(shows(dialog, QStringLiteral("120 MB")) && shows(dialog, QStringLiteral("50.0 GB")));
        QVERIFY(buttonWith(dialog, QStringLiteral("Download"))->isEnabled());
        dialog.findChild<QCheckBox*>()->setChecked(false);
        QVERIFY(shows(dialog, QStringLiteral("117 MB")));
        QVERIFY(!dialog.plan().withBuildings);

        DownloadDialog full(plan, 90'000'000); // no room
        QVERIFY(!buttonWith(full, QStringLiteral("Download"))->isEnabled());
    }

    void offersFoundPlaces()
    {
        QTemporaryDir downloads;
        MapService service(downloads.path(), downloads.filePath(QStringLiteral("ai")));
        AddMapDialog dialog(service, QStringLiteral("en"));
        auto* list = dialog.findChild<QListWidget*>();
        auto* next = buttonWith(dialog, QStringLiteral("Show the download size"));
        QVERIFY(!next->isEnabled());
        const MapArea gyumri{QStringLiteral("Gyumri"),
                             QStringLiteral("Armenia"),
                             {},
                             {40.79, 43.84, 0.0},
                             {43.78, 40.73, 43.88, 40.84}};
        const MapArea isfahan{QStringLiteral("Isfahan"),
                              QStringLiteral("Iran"),
                              {},
                              {32.66, 51.67, 0.0},
                              {51.52, 32.50, 51.87, 32.82}};
        emit service.placesFound({gyumri, isfahan}, 1);
        QCOMPARE(list->count(), 2);
        QVERIFY(next->isEnabled());
        auto* size = dialog.findChild<QComboBox*>();
        QCOMPARE(size->currentData().toInt(), static_cast<int>(MapSize::Small));
        list->setCurrentRow(1);
        QCOMPARE(size->currentData().toInt(), static_cast<int>(MapSize::Large));
        QVERIFY(!list->item(0)->text().contains(QStringLiteral("AI")) &&
                list->item(1)->text().contains(QStringLiteral("AI")));
        emit service.placesFound({}, 0);
        QVERIFY(!next->isEnabled());
    }
};

QTEST_MAIN(TestDemo)
#include "tst_demo.moc"
