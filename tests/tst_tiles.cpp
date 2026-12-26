// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "TestTiles.h"

#include "terraglide/tiles/LabelPlacer.h"
#include "terraglide/tiles/LabelText.h"
#include "terraglide/tiles/MbtilesReader.h"
#include "terraglide/tiles/PlaceFinder.h"
#include "terraglide/tiles/PlaceIndex.h"
#include "terraglide/tiles/SearchText.h"
#include "terraglide/tiles/VectorTile.h"
#include "terraglide/tiles/WebMercator.h"

#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

using namespace TerraGlide;

namespace {

TestTiles::Feature place(const QString& name, const QString& kind, const QString& detail, QPoint at = {2048, 2048})
{
    return {1, {at}, {{QStringLiteral("name"), name}, {QStringLiteral("kind"), kind}, {QStringLiteral("kind_detail"), detail}}};
}

LocalizedName named(const QString& local, const QHash<QString, QString>& byCode)
{
    return {local, byCode};
}

} // namespace

class TestTilesLibrary : public QObject
{
    Q_OBJECT

private slots:
    void projectsToWebMercator()
    {
        QCOMPARE(WebMercator::toWorld(0.0, 0.0), QPointF(0.5, 0.5));
        const GeoPoint yerevan{40.18, 44.51, 0.0};
        const GeoPoint back = WebMercator::fromWorld(WebMercator::toWorld(yerevan.latitudeDeg, yerevan.longitudeDeg));
        QVERIFY(std::abs(back.latitudeDeg - yerevan.latitudeDeg) < 1e-9);
        QVERIFY(std::abs(back.longitudeDeg - yerevan.longitudeDeg) < 1e-9);
        QVERIFY(WebMercator::metresPerWorldUnit(60.0) < WebMercator::metresPerWorldUnit(0.0) * 0.51);
    }

    void decodesFeatures()
    {
        const QByteArray data =
            TestTiles::layer(QStringLiteral("water"),
                             {{3, {{0, 0}, {4096, 0}, {4096, 2048}}, {{QStringLiteral("kind"), QStringLiteral("lake")}}}}) +
            TestTiles::layer(QStringLiteral("places"), {place(QStringLiteral("Երևան"), QStringLiteral("locality"), QStringLiteral("city"))});
        const auto tile = VectorTile::decode(data);
        QVERIFY(tile);
        QCOMPARE(tile->layers().size(), 2);
        const TileFeature& lake = tile->layer(QStringLiteral("water"))->features.first();
        QCOMPARE(lake.type, GeometryType::Polygon);
        QCOMPARE(lake.parts.first(), QPolygonF({{0, 0}, {1, 0}, {1, 0.5}, {0, 0}})); // closed
        QCOMPARE(lake.tag("kind"), QStringLiteral("lake"));
        QCOMPARE(tile->layer(QStringLiteral("places"))->features.first().tag("name"), QStringLiteral("Երևան"));

        const auto only = VectorTile::decode(data, {QStringLiteral("places")});
        QVERIFY(only && only->layers().size() == 1);
    }

    void survivesDamagedTiles()
    {
        const QByteArray good = TestTiles::layer(QStringLiteral("places"), {place(QStringLiteral("A"), QStringLiteral("locality"), QStringLiteral("city"))});
        QVERIFY(VectorTile::decode({})); // an empty tile is valid
        for (qsizetype length = 1; length < good.size(); ++length)
            (void)VectorTile::decode(good.first(length)); // must not crash or hang
        QVERIFY(!VectorTile::decode(good.first(good.size() / 2)));
        QVERIFY(!VectorTile::decode(QByteArray(40, '\xff')));
    }

    void choosesNamesByLanguage()
    {
        const LocalizedName tehran = named(QStringLiteral("تهران"), {{QStringLiteral("en"), QStringLiteral("Tehran")}});
        QCOMPARE(tehran.text(QStringLiteral("fa")), QStringLiteral("تهران")); // the local name is Persian already
        QCOMPARE(tehran.text(QStringLiteral("en")), QStringLiteral("Tehran"));
        QCOMPARE(tehran.text(QStringLiteral("hy")), QStringLiteral("Tehran")); // English rather than a foreign script
        const LocalizedName yerevan = named(QStringLiteral("Երևան"), {{QStringLiteral("en"), QStringLiteral("Yerevan")},
                                                                      {QStringLiteral("fa"), QStringLiteral("ایروان")}});
        QCOMPARE(yerevan.text(QStringLiteral("hy")), QStringLiteral("Երևան"));
        QCOMPARE(yerevan.text(QStringLiteral("fa")), QStringLiteral("ایروان"));
        QCOMPARE(named(QStringLiteral("پونک"), {}).text(QStringLiteral("hy")), QStringLiteral("پونک")); // nothing better
        QVERIFY(!isInScriptOf(QStringLiteral("123"), QStringLiteral("en")));
    }

    void readsMbtilesAndPlaces()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("map.mbtiles"));
        const QPointF world = WebMercator::toWorld(40.18, 44.51) * (1 << 13);
        const QPoint at(static_cast<int>(world.x()), static_cast<int>(world.y()));
        const QByteArray data = TestTiles::layer(
            QStringLiteral("places"),
            {place(QStringLiteral("Kentron"), QStringLiteral("neighbourhood"), QStringLiteral("suburb"), {100, 100}),
             place(QStringLiteral("Yerevan"), QStringLiteral("locality"), QStringLiteral("city")),
             place(QStringLiteral("Yerevan"), QStringLiteral("locality"), QStringLiteral("city")), // the same again
             place(QStringLiteral("Outside"), QStringLiteral("locality"), QStringLiteral("town"), {5000, 10}),
             place(QStringLiteral("ناحیه ۱"), QStringLiteral("macrohood"), QStringLiteral("quarter"), {900, 900})}) +
            TestTiles::layer(QStringLiteral("pois"), {place(QStringLiteral("Peak"), QStringLiteral("peak"), {}, {3000, 3000}),
                                                      place(QStringLiteral("Cafe"), QStringLiteral("cafe"), {}, {10, 10})});
        QVERIFY(TestTiles::writeMbtiles(file, QStringLiteral("44.50,40.17,44.52,40.19"), 13, {{at, data}}));

        MbtilesReader reader;
        QVERIFY2(reader.open(file), qPrintable(reader.error()));
        QCOMPARE(reader.maximumZoom(), 13);
        QCOMPARE(reader.tile(13, at.x(), at.y()), data);
        QVERIFY(reader.tile(13, 0, 0).isEmpty());

        const QList<Place> places = PlaceIndex::read(reader);
        QCOMPARE(places.size(), 3);
        QCOMPARE(places[0].name.local, QStringLiteral("Yerevan")); // most important first
        QCOMPARE(places[0].kind, Place::Kind::City);
        QCOMPARE(places[1].kind, Place::Kind::Peak);
        QCOMPARE(places[2].kind, Place::Kind::District);
        QVERIFY(std::abs(places[0].position.latitudeDeg - 40.18) < 0.05);
    }

    void comparesTextInThreeScripts()
    {
        QCOMPARE(searchText(QStringLiteral("  Café «L'Orange»  №۲ ")), QStringLiteral("cafe lorange no2"));
        QCOMPARE(searchText(QStringLiteral("كوي آزادي")), searchText(QStringLiteral("کوی ازادی"))); // Arabic keyboard
        QCOMPARE(searchText(QStringLiteral("نمایش\u200cگاه")), QStringLiteral("نمایش گاه"));
        QCOMPARE(searchText(QStringLiteral("ԵՐԵՎԱՆ")), searchText(QStringLiteral("Երևան")));
        for (const char* word : {"Cascade", "کاسکاد", "Կասկադ"})
            QCOMPARE(soundOf(searchText(QString::fromUtf8(word))), QStringLiteral("kskt"));
        for (const char* word : {"Yerevan", "Երևան"})
            QCOMPARE(soundOf(searchText(QString::fromUtf8(word))).right(2), QStringLiteral("rn"));
        QCOMPARE(soundsOf(searchText(QStringLiteral("Mashtots Avenue"))), soundsOf(searchText(QStringLiteral("خیابان ماشتوتس"))));
        QCOMPARE(soundsOf(searchText(QStringLiteral("Մաշտոցի պողոտա"))), QStringLiteral("mctw"));
    }

    void findsPlaces()
    {
        const auto poi = [](const QString& name, const QString& english, const QString& kind, QPoint at) {
            return TestTiles::Feature{1, {at}, {{QStringLiteral("name"), name}, {QStringLiteral("name:en"), english}, {QStringLiteral("kind"), kind}}};
        };
        const auto street = [](const QString& name, QPoint a, QPoint b) {
            return TestTiles::Feature{2, {a, b}, {{QStringLiteral("name"), name}, {QStringLiteral("kind"), QStringLiteral("major_road")}}};
        };
        const QByteArray tile =
            TestTiles::layer(QStringLiteral("pois"), {poi(QStringLiteral("Կասկադ Հոսթել"), QStringLiteral("Cascade Hostel"), QStringLiteral("hostel"), {2100, 2100}),
                                                      poi(QStringLiteral("Կասկադ"), QStringLiteral("Cascade"), QStringLiteral("attraction"), {2048, 2048}),
                                                      poi(QStringLiteral("Կասկադ"), QStringLiteral("Cascade"), QStringLiteral("cafe"), {1000, 1000}),
                                                      poi(QStringLiteral("Ծառ"), QStringLiteral("Cascade tree"), QStringLiteral("tree"), {10, 10})}) +
            TestTiles::layer(QStringLiteral("roads"), {street(QStringLiteral("Abovyan Street"), {0, 0}, {4000, 0}),
                                                       street(QStringLiteral("Abovyan Street"), {0, 400}, {4000, 400})});
        const QPointF world = WebMercator::toWorld(40.19, 44.515) * (1 << 15);
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("p.mbtiles"));
        QVERIFY(TestTiles::writeMbtiles(file, QStringLiteral("44.51,40.18,44.52,40.20"), 15, {{QPoint(static_cast<int>(world.x()), static_cast<int>(world.y())), tile}}));

        const auto finder = PlaceFinder::read(file);
        QCOMPARE(finder->size(), 4); // no tree, one street
        const GeoPoint here{40.19, 44.515, 0.0};
        for (const char* typed : {"cascade", "CASC", "Կասկադ", "کاسکاد"}) {
            const auto hits = finder->find(QString::fromUtf8(typed), here);
            QCOMPARE(hits.size(), 3);
            QCOMPARE(hits[0].category, PlaceFinder::Category::Sight);
            QVERIFY(std::abs(hits[0].place.position.latitudeDeg - 40.19) < 0.01);
        }
        QCOMPARE(finder->find(QStringLiteral("cascade hos"), here).size(), 1);
        QCOMPARE(finder->find(QStringLiteral("cascade"), here, 2).size(), 2);
        QCOMPARE(finder->find(QStringLiteral("آبوویان"), here).size(), 1);
        QCOMPARE(finder->find(QStringLiteral("abov"), here).size(), 1);
        QCOMPARE(finder->find(QStringLiteral("کاسکاد هاستل"), here).size(), 1); // only the hostel sounds like both words
        QVERIFY(finder->find(QStringLiteral("zzz"), here).isEmpty());
        QVERIFY(finder->find(QStringLiteral(" - "), here).isEmpty());
        QCOMPARE(PlaceFinder::read(dir.filePath(QStringLiteral("missing.mbtiles")))->size(), 0);
    }

    void findsPlacesInTheDownloadedMaps_data()
    {
        QTest::addColumn<QString>("map");
        QTest::addColumn<QString>("typed");
        QTest::addColumn<double>("latitude");
        QTest::addColumn<double>("longitude");
        const auto row = [](const char* map, const char* typed, double latitude, double longitude) {
            QTest::addRow("%s %s", map, typed) << QString::fromUtf8(map) << QString::fromUtf8(typed) << latitude << longitude;
        };
        row("yerevan", "کاسکاد", 40.1915, 44.5156);
        row("yerevan", "cascade", 40.1915, 44.5156);
        row("yerevan", "Կասկադ", 40.1915, 44.5156);
        row("yerevan", "میدان جمهوری", 40.1777, 44.5126);
        row("yerevan", "republic square", 40.1777, 44.5126);
        row("yerevan", "اپرا", 40.186, 44.515);
        row("tehran", "برج میلاد", 35.7447, 51.3753);
        row("tehran", "milad tower", 35.7447, 51.3753);
        row("tehran", "برج آزادی", 35.6997, 51.3380);
        row("tehran", "azadi", 35.6997, 51.3380);
        row("tehran", "میدان ونک", 35.7575, 51.4100);
        row("tehran", "تجریش", 35.806, 51.43);
        row("tehran", "پل طبیعت", 35.7545, 51.4205);
        row("tehran", "ولیعصر", 35.742, 51.41);
        row("tehran", "valiasr street", 35.742, 51.41);
        row("tehran", "ولی عصر", 35.742, 51.41);
    }

    void findsPlacesInTheDownloadedMaps()
    {
        QFETCH(QString, map);
        QFETCH(QString, typed);
        QFETCH(double, latitude);
        QFETCH(double, longitude);
        const QString file = QStringLiteral(TG_SOURCE_DIR "/data/demo-%1/basemap.mbtiles").arg(map);
        if (!QFile::exists(file))
            QSKIP("map not downloaded");
        static QHash<QString, std::shared_ptr<const PlaceFinder>> finders;
        QElapsedTimer timer;
        timer.start();
        if (!finders.contains(map)) {
            finders.insert(map, PlaceFinder::read(file));
            qInfo() << finders[map]->size() << "places read in" << timer.restart() << "ms";
        }
        const GeoPoint start = map == QLatin1String("tehran") ? GeoPoint{35.7392, 51.3787, 0.0} : GeoPoint{40.1857, 44.5146, 0.0};
        const auto hits = finders[map]->find(typed, start);
        const auto ms = timer.elapsed();
        for (const auto& hit : hits) {
            const Place* district = finders[map]->districtAt(hit.place.position);
            qInfo().noquote() << hit.place.name.text(QStringLiteral("fa")) << '|' << hit.place.name.text(QStringLiteral("en")) << static_cast<int>(hit.category)
                              << hit.place.position.latitudeDeg << hit.place.position.longitudeDeg << (district ? district->name.text(QStringLiteral("fa")) : QString());
        }
        qInfo() << "search ms" << ms;
        QVERIFY(!hits.isEmpty());
        QVERIFY(std::abs(hits[0].place.position.latitudeDeg - latitude) < 0.012);
        QVERIFY(std::abs(hits[0].place.position.longitudeDeg - longitude) < 0.012);
        QVERIFY2(ms < 500, "typing must stay fluid");
    }

    void refusesOtherFiles()
    {
        MbtilesReader reader;
        QVERIFY(!reader.open(QStringLiteral("does-not-exist.mbtiles")));
        QVERIFY(!reader.error().isEmpty());
        QVERIFY(!QFile::exists(QStringLiteral("does-not-exist.mbtiles")));
        QTemporaryDir dir;
        const QString raster = dir.filePath(QStringLiteral("raster.mbtiles"));
        QVERIFY(TestTiles::writeMbtiles(raster, QStringLiteral("0,0,1,1"), 5, {}, QStringLiteral("png")));
        QVERIFY(!reader.open(raster));
        QVERIFY(reader.tile(5, 0, 0).isEmpty());
    }

    void unpacksGzip()
    {
        const QByteArray packed = QByteArray::fromHex("1f8b08000000000000ffedc4211100000804b02ac4a108eeefe8ef8881d9c47a92adb66ddbb66ddbb66ddbb66ddbb66ddbb66d7b3e3f59a6a153e02e0000");
        QCOMPARE(MbtilesReader::gunzip(packed), QByteArray("Hello ").repeated(2000));
        QCOMPARE(MbtilesReader::gunzip("plain"), QByteArray("plain")); // not packed: unchanged
        QVERIFY(MbtilesReader::gunzip(packed.first(12)).isEmpty()); // cut off
    }

    void keepsLabelsApart()
    {
        LabelPlacer placer(QRectF(0, 0, 200, 100));
        QVERIFY(placer.place({10, 10, 50, 12}));
        QVERIFY(!placer.place({40, 15, 50, 12})); // overlaps
        QVERIFY(!placer.place({62, 10, 50, 12})); // too close
        QVERIFY(placer.place({80, 10, 50, 12}));
        QVERIFY(!placer.place({180, 10, 50, 12})); // leaves the area
    }
};

QTEST_GUILESS_MAIN(TestTilesLibrary)
#include "tst_tiles.moc"
