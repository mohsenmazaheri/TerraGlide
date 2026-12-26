// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "TestTiles.h"

#include "terraglide/tiles/LabelPlacer.h"
#include "terraglide/tiles/LabelText.h"
#include "terraglide/tiles/MbtilesReader.h"
#include "terraglide/tiles/PlaceIndex.h"
#include "terraglide/tiles/VectorTile.h"
#include "terraglide/tiles/WebMercator.h"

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
