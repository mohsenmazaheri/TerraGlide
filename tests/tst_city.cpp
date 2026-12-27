// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/city/City.h"
#include "terraglide/city/CityTile.h"
#include "terraglide/city/GroundPainter.h"
#include "terraglide/tiles/WebMercator.h"
#include "TestTiles.h"

#include <algorithm>
#include <cmath>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QTest>
#include <QThreadPool>

using namespace TerraGlide;
using TestTiles::Feature;

namespace {

double areaOf(const QPolygonF& ring)
{
    double twice = 0.0;
    for (qsizetype i = 0; i < ring.size(); ++i) {
        const QPointF& a = ring[i];
        const QPointF& b = ring[(i + 1) % ring.size()];
        twice += a.x() * b.y() - b.x() * a.y();
    }
    return twice / 2.0;
}

/// Sum of the triangles; -1 when one of them is turned the wrong way.
double areaOfTriangles(const QPolygonF& outline, const QList<QPolygonF>& holes)
{
    QPolygonF points = outline;
    for (const QPolygonF& hole : holes)
        points += hole;
    const QList<int> triangles = triangulate(outline, holes);
    double sum = 0.0;
    for (qsizetype i = 0; i + 2 < triangles.size(); i += 3) {
        const double area =
            areaOf({points[triangles[i]], points[triangles[i + 1]], points[triangles[i + 2]]});
        if (area <= 0.0)
            return -1.0;
        sum += area;
    }
    return sum;
}

const QPoint Tile{20437, 12342};         // in Yerevan
constexpr double UnitM = 933.0 / 4096.0; // about, at this latitude

Feature square(const QString& kind, QPoint corner, int size,
               const QList<std::pair<QString, QString>>& more = {})
{
    Feature feature;
    feature.type = 3; // clockwise on screen: an outer ring
    feature.points = {corner, corner + QPoint(size, 0), corner + QPoint(size, size),
                      corner + QPoint(0, size)};
    feature.tags = {{QStringLiteral("kind"), kind}};
    feature.tags += more;
    return feature;
}

QByteArray basemapTile()
{
    Feature road;
    road.type = 2;
    road.points = {{0, 2048}, {4096, 2048}};
    road.tags = {{QStringLiteral("kind"), QStringLiteral("major_road")},
                 {QStringLiteral("kind_detail"), QStringLiteral("primary")}};
    return TestTiles::layer(
               QStringLiteral("buildings"),
               {square(QStringLiteral("building"), {1000, 1000}, 100,
                       {{QStringLiteral("height"), QStringLiteral("42")}}),
                square(QStringLiteral("building"), {500, 1000}, 60),
                square(QStringLiteral("building"), {-80, 1000}, 100), // its middle is in the neighbour tile
                square(QStringLiteral("building_part"), {1000, 1000}, 50)}) +
           TestTiles::layer(QStringLiteral("landuse"), {square(QStringLiteral("park"), {2500, 2500}, 1000)}) +
           TestTiles::layer(QStringLiteral("water"), {square(QStringLiteral("lake"), {200, 3000}, 600)}) +
           TestTiles::layer(QStringLiteral("roads"), {road});
}

/// World rectangle of a part of the test tile, in the 4096 grid.
QRectF partOfTile(QRectF part)
{
    const double count = std::exp2(CityTile::Zoom);
    return {(Tile.x() + part.x() / 4096.0) / count, (Tile.y() + part.y() / 4096.0) / count,
            part.width() / 4096.0 / count, part.height() / 4096.0 / count};
}

/// Pixels with a colour channel above alpha, which premultiplied colours must not have.
int overflows(const QImage& image)
{
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        count += static_cast<int>(std::count_if(line, line + image.width(), [](QRgb pixel) {
            return std::max({qRed(pixel), qGreen(pixel), qBlue(pixel)}) > qAlpha(pixel);
        }));
    }
    return count;
}

} // namespace

class TestCity : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    std::shared_ptr<const City> m_city;

private slots:
    void initTestCase()
    {
        QVERIFY(TestTiles::writeMbtiles(m_dir.filePath(QStringLiteral("map.mbtiles")),
                                        QStringLiteral("44.5,40.1,44.6,40.3"), CityTile::Zoom,
                                        {{Tile, basemapTile()}}));
        const auto catalog =
            DataCatalog::fromJson(R"({"version": 1, "name": "T", "bounds": [44.5, 40.1, 44.6, 40.3],
            "city": {"lowFloors": [2, 2], "highFloors": [5, 5], "pitchedRoofs": 0},
            "layers": [{"id": "map", "kind": "vectorTiles", "path": "map.mbtiles"}]})",
                                  QDir(m_dir.path()));
        QVERIFY(catalog);
        m_city = City::load(*catalog);
        QVERIFY(m_city);
    }

    void triangulates()
    {
        const QPolygonF square{{0, 0}, {10, 0}, {10, 10}, {0, 10}};
        QCOMPARE(areaOfTriangles(square, {}), 100.0);
        const QPolygonF corner{{0, 0}, {10, 0}, {10, 4}, {4, 4}, {4, 10}, {0, 10}};
        QCOMPARE(areaOfTriangles(corner, {}), areaOf(corner));
        const QPolygonF courtyard{{3, 3}, {3, 7}, {7, 7}, {7, 3}}; // clockwise
        QCOMPARE(areaOfTriangles(square, {courtyard}), 84.0);
        const QPolygonF second{{1, 1}, {1, 2}, {2, 2}, {2, 1}};
        QCOMPARE(areaOfTriangles(square, {courtyard, second}), 83.0);
        QCOMPARE(areaOfTriangles({{0, 0}, {5, 0}, {10, 0}, {10, 10}, {0, 10}}, {}),
                 100.0); // a point on a straight wall

        (void)triangulate({{0, 0}, {10, 10}, {10, 0}, {0, 10}},
                          {}); // crosses itself: anything, but it must end
        (void)triangulate({{0, 0}, {0, 0}, {0, 0}, {0, 0}}, {});
        QVERIFY(triangulate({}, {}).isEmpty());
    }

    void inventsHousesOnlyWhereTheMapHasNone()
    {
        // Streets everywhere; mapped houses in the western half only; a park in the south-east.
        QList<Feature> streets;
        for (int at = 256; at < 4096; at += 512) {
            Feature street;
            street.type = 2;
            street.points = {{0, at}, {4096, at}};
            street.tags = {{QStringLiteral("kind"), QStringLiteral("minor_road")},
                           {QStringLiteral("kind_detail"), QStringLiteral("residential")}};
            streets.append(street);
        }
        QList<Feature> houses;
        for (int x = 40; x < 1980; x += 100) {
            for (int y = 330; y < 4000; y += 512)
                houses.append(square(QStringLiteral("building"), {x, y}, 80));
        }
        const auto map =
            VectorTile::decode(TestTiles::layer(QStringLiteral("roads"), streets) +
                               TestTiles::layer(QStringLiteral("buildings"), houses) +
                               TestTiles::layer(QStringLiteral("landuse"),
                                                {square(QStringLiteral("park"), {2600, 2600}, 1400)}));
        QVERIFY(map);
        const TileId id{CityTile::Zoom, Tile.x(), Tile.y()};
        CityStyle style;
        QCOMPARE(CityTile::build(id, *map, nullptr, style).buildings.size(), houses.size()); // off by default
        style.inventHouses = true;
        const CityTile tile = CityTile::build(id, *map, nullptr, style);
        const auto added = tile.buildings.mid(houses.size());
        QVERIFY2(added.size() > 100, qPrintable(QString::number(added.size())));
        const double parkWest = (2600.0 / 4096.0 - 0.5) * tile.sizeM.width();
        const double parkNorth = (0.5 - 2600.0 / 4096.0) * tile.sizeM.height();
        for (qsizetype i = 0; i < added.size(); ++i) {
            const CityBuilding& house = added[i];
            QVERIFY(house.box.center().x() > -80.0); // the west is mapped
            QVERIFY(areaOf(house.outline) > 60.0 && house.heightM > 2.0);
            const bool inPark = house.box.center().x() > parkWest && house.box.right() < parkWest + 300.0 &&
                                house.box.center().y() < parkNorth && house.box.top() > parkNorth - 300.0;
            QVERIFY(!inPark);
            for (const CityRoad& road : tile.roads)
                QVERIFY(!road.path.intersects(house.box.adjusted(0.5, 0.5, -0.5, -0.5)) ||
                        road.lines.size() > 1);
            for (qsizetype j = 0; j < i; ++j)
                QVERIFY(!house.box.adjusted(1.0, 1.0, -1.0, -1.0).intersects(added[j].box));
        }
        QCOMPARE(CityTile::build(id, *map, nullptr, style).buildings.size(),
                 tile.buildings.size()); // the same every time
    }

    void readsBuildings()
    {
        const City::TilePtr tile = m_city->tile(Tile.x(), Tile.y());
        QVERIFY(tile);
        QVERIFY2(std::abs(tile->sizeM.width() - 933.0) < 8.0,
                 qPrintable(QString::number(tile->sizeM.width())));
        QCOMPARE(tile->buildings.size(), 2); // no parts, nothing that belongs to the neighbour
        const CityBuilding& tower = tile->buildings[0];
        QCOMPARE(tower.heightM, 42.0); // from the map
        QVERIFY(areaOf(tower.outline) > 0.0);
        QVERIFY(std::abs(tower.box.width() - 100.0 * UnitM) < 0.5);
        QVERIFY(tower.box.center().x() < 0.0 && tower.box.center().y() > 0.0); // north-west of the middle
        QVERIFY(std::abs(tile->buildings[1].heightM - 6.7) < 0.01); // guessed: two floors, small house
        QCOMPARE(tile->buildingAt(tower.box.center()), &tower);
        QCOMPARE(tile->buildingAt({0.0, 0.0}), nullptr);
        QVERIFY(!m_city->tile(Tile.x() + 1, Tile.y()));
    }

    void prefersTheBuildingsFile()
    {
        QVERIFY(TestTiles::writeMbtiles(
            m_dir.filePath(QStringLiteral("more.mbtiles")), QStringLiteral("44.5,40.1,44.6,40.3"),
            CityTile::Zoom,
            {{Tile, TestTiles::layer(QStringLiteral("buildings"),
                                     {square(QStringLiteral("building"), {300, 300}, 200)})}}));
        const auto catalog =
            DataCatalog::fromJson(R"({"version": 1, "name": "T", "bounds": [44.5, 40.1, 44.6, 40.3],
            "layers": [{"id": "map", "kind": "vectorTiles", "path": "map.mbtiles"},
                       {"id": "more", "kind": "buildings", "path": "more.mbtiles"}]})",
                                  QDir(m_dir.path()));
        QVERIFY(catalog);
        const auto city = City::load(*catalog);
        QVERIFY(city);
        QCOMPARE(city->tile(Tile.x(), Tile.y())->buildings.size(), 1);
    }

    void buildsLandmarksFromTheirParts()
    {
        const auto part = [](QPoint corner, int size, const char* from, const char* to) {
            return square(QStringLiteral("building_part"), corner, size,
                          {{QStringLiteral("min_height"), QLatin1String(from)},
                           {QStringLiteral("height"), QLatin1String(to)}});
        };
        const QByteArray tower =
            TestTiles::layer(QStringLiteral("buildings"),
                             {square(QStringLiteral("building"), {1000, 1000}, 100,
                                     {{QStringLiteral("height"), QStringLiteral("435")}}),
                              square(QStringLiteral("building"), {1600, 1600}, 100,
                                     {{QStringLiteral("height"), QStringLiteral("20")}}),
                              part({1000, 1000}, 100, "0", "30"), part({1030, 1030}, 40, "30", "250"),
                              part({950, 950}, 200, "250", "300")});
        QVERIFY(TestTiles::writeMbtiles(m_dir.filePath(QStringLiteral("tower.mbtiles")),
                                        QStringLiteral("44.5,40.1,44.6,40.3"), CityTile::Zoom,
                                        {{Tile, tower}}));
        const auto catalog =
            DataCatalog::fromJson(R"({"version": 1, "name": "T", "bounds": [44.5, 40.1, 44.6, 40.3],
            "layers": [{"id": "map", "kind": "vectorTiles", "path": "tower.mbtiles"}]})",
                                  QDir(m_dir.path()));
        const City::TilePtr tile = City::load(*catalog)->tile(Tile.x(), Tile.y());
        QCOMPARE(tile->buildings.size(), 4); // the plain block of the tower is gone, its neighbour is not
        QCOMPARE(tile->buildings[0].heightM, 20.0);
        const CityBuilding& shaft = tile->buildings[2];
        QCOMPARE(shaft.fromM, 30.0);
        QCOMPARE(shaft.heightM, 250.0);
        QVERIFY(shaft.bareShaft && !tile->buildings[3].bareShaft);
        QCOMPARE(shaft.seed, tile->buildings[3].seed);
    }

    void plantsTreesOnlyOnFreeGround()
    {
        const City::TilePtr tile = m_city->tile(Tile.x(), Tile.y());
        int inPark = 0;
        for (const CityTree& tree : tile->trees) {
            QVERIFY(!tile->buildingAt(tree.at));
            QVERIFY(std::abs(tree.at.y()) > 6.0); // the road runs through the middle
            inPark += std::any_of(tile->areas.begin(), tile->areas.end(), [&](const CityArea& area) {
                return area.kind == CityArea::Kind::Grass && area.path.contains(tree.at);
            });
        }
        QVERIFY2(inPark > 100, qPrintable(QString::number(inPark)));
        QVERIFY(tile->trees.size() > inPark); // and some along the avenue
    }

    void isTheSameEveryTime()
    {
        const auto again = VectorTile::decode(basemapTile());
        QVERIFY(again);
        const CityTile fresh =
            CityTile::build({CityTile::Zoom, Tile.x(), Tile.y()}, *again, nullptr, m_city->style());
        const City::TilePtr tile = m_city->tile(Tile.x(), Tile.y());
        QCOMPARE(fresh.trees.size(), tile->trees.size());
        for (qsizetype i = 0; i < fresh.trees.size(); ++i)
            QCOMPARE(fresh.trees[i].at, tile->trees[i].at);
        QCOMPARE(fresh.buildings[1].seed, tile->buildings[1].seed);
    }

    void paintsTheGround()
    {
        const QImage image = GroundPainter::paint(*m_city, partOfTile({0, 0, 4096, 4096}), 1024);
        QCOMPARE(image.size(), QSize(1024, 1024));
        const auto at = [&](int x, int y) { return image.pixelColor(x / 4, y / 4); };
        const QColor water = at(500, 3300);
        QVERIFY(water.alpha() > 200 && water.blue() > water.red() + 20);
        const QColor park = at(3000, 2540); // near the edge, few shadows
        QVERIFY(park.alpha() > 100 && park.green() > park.blue());
        QVERIFY(at(2048, 2048).alpha() > 230); // the road is opaque ...
        QVERIFY(at(2048, 600).alpha() < 60);   // ... open country shows the satellite image

        // The shadow of the 42 m tower falls to the north-west; the south stays bright.
        const auto light = [&](int x, int y) { return qGray(at(x, y).rgb()); };
        QVERIFY2(light(975, 940) + 25 < light(1050, 1140), qPrintable(QString::number(light(975, 940))));
    }

    void hasNoWrongColors() // a channel above alpha wraps around later: glaring cyan dots
    {
        QCOMPARE(overflows(GroundPainter::paint(*m_city, partOfTile({800, 800, 512, 512}), 256)), 0);
        QCOMPARE(overflows(GroundPainter::paint(*m_city, partOfTile({0, 0, 4096, 4096}), 512)), 0);
    }

    void neighboursFitTogether()
    {
        const QImage whole = GroundPainter::paint(*m_city, partOfTile({2048, 1536, 1024, 1024}), 512);
        const QImage right = GroundPainter::paint(*m_city, partOfTile({2560, 1536, 512, 512}), 256);
        int different = 0;
        for (int y = 0; y < 256; ++y) {
            for (int x = 0; x < 256; ++x) {
                if (std::abs(qGray(whole.pixel(256 + x, y)) - qGray(right.pixel(x, y))) > 40 &&
                    std::abs(qAlpha(whole.pixel(256 + x, y)) - qAlpha(right.pixel(x, y))) > 40)
                    ++different;
            }
        }
        QVERIFY2(different < 256 * 256 / 50, qPrintable(QString::number(different)));
    }

    void survivesManyThreads()
    {
        const City::TilePtr first = m_city->tile(Tile.x(), Tile.y());
        std::atomic_int same{0};
        QThreadPool pool;
        pool.setMaxThreadCount(8);
        for (int i = 0; i < 64; ++i) {
            pool.start([&, i] {
                same += m_city->tile(Tile.x(), Tile.y()) == first;
                (void)GroundPainter::paint(*m_city, partOfTile({i * 16.0, 900.0, 256, 256}), 64);
            });
        }
        pool.waitForDone();
        QCOMPARE(same.load(), 64);
    }

    void readsTheDownloadedCities_data()
    {
        QTest::addColumn<QString>("id");
        QTest::addColumn<QPointF>("center"); // longitude, latitude
        QTest::newRow("yerevan") << QStringLiteral("yerevan") << QPointF(44.513, 40.178);
        QTest::newRow("tehran") << QStringLiteral("tehran") << QPointF(51.405, 35.735);
    }

    void readsTheDownloadedCities()
    {
        QFETCH(QString, id);
        QFETCH(QPointF, center);
        const auto catalog =
            DataCatalog::load(QStringLiteral(TG_SOURCE_DIR "/resources/catalogs/%1.json").arg(id),
                              QDir(QStringLiteral(TG_SOURCE_DIR "/data")));
        QVERIFY(catalog);
        if (!catalog->missingFiles().isEmpty())
            QSKIP("map data not built (tools/fetch-demo-data.sh)");
        const auto city = City::load(*catalog);
        QVERIFY(city);
        const QPointF world = WebMercator::toWorld(center.y(), center.x()) * std::exp2(CityTile::Zoom);
        QElapsedTimer timer;
        timer.start();
        const City::TilePtr tile = city->tile(static_cast<int>(world.x()), static_cast<int>(world.y()));
        const qint64 built = timer.restart();
        QVERIFY(tile);
        QVERIFY2(tile->buildings.size() > 200, qPrintable(QString::number(tile->buildings.size())));
        QVERIFY(tile->roads.size() > 50 && tile->trees.size() > 100);
        double wrong = 0.0;
        double all = 0.0;
        for (const CityBuilding& building : tile->buildings) {
            double expected = areaOf(building.outline);
            for (const QPolygonF& hole : building.holes)
                expected += areaOf(hole);
            all += expected;
            wrong += std::abs(expected - areaOfTriangles(building.outline, building.holes));
        }
        QVERIFY2(wrong < 0.01 * all, qPrintable(QStringLiteral("%1 of %2 m2").arg(wrong).arg(all)));
        timer.restart();
        const double size = 1.0 / std::exp2(CityTile::Zoom + 2);
        const QImage image =
            GroundPainter::paint(*city, QRectF(world / std::exp2(CityTile::Zoom), QSizeF(size, size)), 256);
        QCOMPARE(overflows(image), 0);
        qInfo() << "city tile" << built << "ms, ground image" << timer.elapsed() << "ms";
        if (const QString file = qEnvironmentVariable("TG_SAVE_GROUND"); !file.isEmpty())
            QVERIFY(image.save(file.arg(id)));
    }
};

QTEST_GUILESS_MAIN(TestCity)
#include "tst_city.moc"
