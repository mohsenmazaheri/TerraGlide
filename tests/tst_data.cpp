// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/data/DataCatalog.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace TerraGlide;

namespace {

QByteArray catalogJson(const QByteArray& layers, const QByteArray& extra = {})
{
    return R"({"version": 1, "name": "Test", "bounds": [51.0, 35.0, 52.0, 36.0], )" + extra + R"("layers": )" +
           layers + "}";
}

const QByteArray TwoLayers = R"([
    {"id": "dem", "kind": "elevation", "path": "a/dem.tif", "verticalDatum": "EGM2008", "attribution": "Copernicus"},
    {"id": "base", "kind": "vectorTiles", "path": "a/base.mbtiles", "attribution": "OSM"},
    {"id": "places", "kind": "features", "path": "a/places.gpkg", "attribution": "OSM"}
])";

} // namespace

class TestData : public QObject
{
    Q_OBJECT

private slots:
    void parsesACatalog()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        QVERIFY(QDir(root.path()).mkpath(QStringLiteral("a")));
        QFile dem(root.filePath(QStringLiteral("a/dem.tif")));
        QVERIFY(dem.open(QIODevice::WriteOnly));
        dem.close();

        QString error;
        const auto catalog = DataCatalog::fromJson(catalogJson(TwoLayers), QDir(root.path()), &error);
        QVERIFY2(catalog, qPrintable(error));
        QCOMPARE(catalog->name(), QStringLiteral("Test"));
        QCOMPARE(catalog->layers().size(), 3);

        const DataLayer* demLayer = catalog->layer(QStringLiteral("dem"));
        QVERIFY(demLayer);
        QCOMPARE(demLayer->kind, LayerKind::Elevation);
        QCOMPARE(demLayer->verticalDatum, QStringLiteral("EGM2008"));
        QVERIFY(demLayer->exists);
        QCOMPARE(demLayer->absolutePath, QDir::cleanPath(root.filePath(QStringLiteral("a/dem.tif"))));
        QVERIFY(!catalog->layer(QStringLiteral("nope")));

        QCOMPARE(catalog->missingFiles().size(), 2);
        QCOMPARE(catalog->layersOf(LayerKind::VectorTiles).size(), 1);
        QCOMPARE(catalog->attributions(), QStringList({QStringLiteral("Copernicus"), QStringLiteral("OSM")}));
    }

    void defaultsHomeToTheCenter()
    {
        const auto catalog = DataCatalog::fromJson(catalogJson(TwoLayers), QDir::current());
        QVERIFY(catalog);
        QCOMPARE(catalog->home().latitudeDeg, 35.5);
        QCOMPARE(catalog->home().longitudeDeg, 51.5);
        QVERIFY(catalog->home().altitudeM > 0.0);
    }

    void readsHome()
    {
        const auto catalog = DataCatalog::fromJson(
            catalogJson(TwoLayers, R"("home": {"lat": 35.7, "lon": 51.34, "alt": 2500, "heading": 45}, "names": {"fa": "آزمایش"}, )"), QDir::current());
        QVERIFY(catalog);
        QCOMPARE(catalog->home(), GeoPoint({35.7, 51.34, 2500.0}));
        QVERIFY(catalog->bounds().contains(catalog->home()));
        QCOMPARE(catalog->homeHeadingDeg(), 45.0);
        QCOMPARE(catalog->name(QStringLiteral("fa")), QStringLiteral("آزمایش"));
        QCOMPARE(catalog->name(QStringLiteral("hy")), QStringLiteral("Test")); // no Armenian name given
    }

    void rejectsInvalidCatalogs_data()
    {
        QTest::addColumn<QByteArray>("json");
        QTest::addColumn<QString>("message");
        QTest::newRow("not json") << QByteArray("{") << QStringLiteral("invalid JSON");
        QTest::newRow("array") << QByteArray("[]") << QStringLiteral("JSON object");
        QTest::newRow("version") << QByteArray(R"({"version": 2})") << QStringLiteral("version");
        QTest::newRow("name") << QByteArray(R"({"version": 1, "bounds": [0,0,1,1], "layers": []})")
                              << QStringLiteral("name");
        QTest::newRow("bounds order") << QByteArray(R"({"version": 1, "name": "x", "bounds": [52,35,51,36]})")
                                      << QStringLiteral("bounds");
        QTest::newRow("bounds type") << QByteArray(R"({"version": 1, "name": "x", "bounds": [0,0,"1",1]})")
                                     << QStringLiteral("numbers");
        QTest::newRow("no layers") << catalogJson("[]") << QStringLiteral("at least one layer");
        QTest::newRow("duplicate id") << catalogJson(R"([{"id":"a","kind":"imagery","path":"x"},
                                                         {"id":"a","kind":"imagery","path":"y"}])")
                                      << QStringLiteral("duplicate");
        QTest::newRow("unknown kind") << catalogJson(R"([{"id":"a","kind":"lidar","path":"x"}])")
                                      << QStringLiteral("kind");
        QTest::newRow("no path") << catalogJson(R"([{"id":"a","kind":"imagery"}])") << QStringLiteral("path");
        QTest::newRow("bad home") << catalogJson(TwoLayers, R"("home": {"lat": 95, "lon": 51}, )")
                                  << QStringLiteral("home");
    }

    void rejectsInvalidCatalogs()
    {
        QFETCH(QByteArray, json);
        QFETCH(QString, message);
        QString error;
        QVERIFY(!DataCatalog::fromJson(json, QDir::current(), &error));
        QVERIFY2(error.contains(message), qPrintable(error));
    }

    void convertsLayerKinds()
    {
        for (LayerKind kind : {LayerKind::Elevation, LayerKind::Imagery, LayerKind::Features, LayerKind::VectorTiles})
            QCOMPARE(layerKindFromString(layerKindToString(kind)), kind);
        QVERIFY(!layerKindFromString(QStringLiteral("Elevation")));
    }

    void loadsTheBuiltInMaps_data()
    {
        QTest::addColumn<QString>("id");
        QTest::addColumn<QString>("datum");
        QTest::addColumn<QString>("armenianName");
        QTest::newRow("Yerevan") << QStringLiteral("yerevan") << QStringLiteral("EGM96") << QStringLiteral("Երևան");
        QTest::newRow("Tehran") << QStringLiteral("tehran") << QStringLiteral("EGM2008") << QStringLiteral("Թեհրան");
    }

    void loadsTheBuiltInMaps()
    {
        QFETCH(QString, id);
        QFETCH(QString, datum);
        QFETCH(QString, armenianName);
        QString error;
        const auto catalog = DataCatalog::load(QStringLiteral(TG_SOURCE_DIR "/resources/catalogs/%1.json").arg(id),
                                               QDir(QStringLiteral(TG_SOURCE_DIR "/data")), &error);
        QVERIFY2(catalog, qPrintable(error));
        QVERIFY(catalog->bounds().contains(catalog->home()));
        QCOMPARE(catalog->name(QStringLiteral("hy")), armenianName);
        QVERIFY(!catalog->name(QStringLiteral("fa")).isEmpty());
        QCOMPARE(catalog->layersOf(LayerKind::Elevation).size(), 2); // the region first, the city on top
        QCOMPARE(catalog->layersOf(LayerKind::Imagery).size(), 2);
        QCOMPARE(catalog->layersOf(LayerKind::VectorTiles).size(), 1);
        QCOMPARE(catalog->layer(QStringLiteral("dem"))->verticalDatum, datum);
        const bool tehran = id == QLatin1String("tehran"); // needs more buildings than OpenStreetMap has
        QCOMPARE(catalog->layersOf(LayerKind::Buildings).size(), tehran ? 1 : 0);
        QCOMPARE(catalog->attributions().size(), tehran ? 4 : 3);
        QVERIFY(catalog->cityStyle().walls.size() >= 5);
    }

    void readsTheCityStyle()
    {
        const auto styled = [](const QByteArray& city) {
            return DataCatalog::fromJson(R"({"version": 1, "name": "A", "bounds": [1, 1, 2, 2], "city": )" + city +
                                             R"(, "layers": [{"id": "a", "kind": "imagery", "path": "a.tif"}]})", QDir());
        };
        const auto good = styled("{\"highFloors\": [4, 9], \"pitchedRoofs\": 0.5, \"walls\": [\"#d8cdbb\"]}");
        QVERIFY(good);
        QCOMPARE(good->cityStyle().highFloorsMax, 9);
        QCOMPARE(good->cityStyle().lowFloorsMin, CityStyle().lowFloorsMin); // the rest keeps its default
        QCOMPARE(good->cityStyle().walls, QList<quint32>{0xFFD8CDBBU});
        for (const char* bad : {"{\"highFloors\": [9, 4]}", "{\"lowFloors\": [0, 4]}", "{\"pitchedRoofs\": 2}", "{\"walls\": []}",
                                "{\"walls\": [\"red\"]}"})
            QVERIFY2(!styled(bad), bad);
    }

    void reportsUnreadableFiles()
    {
        QString error;
        QVERIFY(!DataCatalog::load(QStringLiteral("does-not-exist.json"), QDir::current(), &error));
        QVERIFY(error.contains(QStringLiteral("cannot open")));
    }
};

QTEST_GUILESS_MAIN(TestData)
#include "tst_data.moc"
