// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "MapViewport.h"
#include "PlaceSearch.h"
#include "TestTiles.h"
#include "TilePainter.h"
#include "VectorMapView.h"
#include "terraglide/tiles/WebMercator.h"

#include <QLineEdit>
#include <QListWidget>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

using namespace TerraGlide;

namespace {

const GeoPoint Center{40.18, 44.51, 1500.0};

bool near(const GeoPoint& a, const GeoPoint& b, double tolerance = 1e-7)
{
    return std::abs(a.latitudeDeg - b.latitudeDeg) < tolerance && std::abs(a.longitudeDeg - b.longitudeDeg) < tolerance;
}

MapViewport viewportAt(double zoom)
{
    MapViewport viewport;
    viewport.setSize({640, 480});
    viewport.setCenter(Center);
    viewport.setZoom(zoom, 5.0, 18.0);
    return viewport;
}

} // namespace

class TestMap2d : public QObject
{
    Q_OBJECT

private slots:
    void convertsBetweenScreenAndMap()
    {
        const MapViewport viewport = viewportAt(12.4);
        QVERIFY(QLineF(viewport.toScreen(Center), {320, 240}).length() < 1e-6);
        const QPointF pixel(37, 401);
        QVERIFY(QLineF(viewport.toScreen(viewport.toGeo(pixel)), pixel).length() < 1e-6);
        QVERIFY(viewport.toGeo({320, 0}).latitudeDeg > Center.latitudeDeg); // north is up
    }

    void zoomsAroundThePointer()
    {
        MapViewport viewport = viewportAt(12.0);
        const QPointF pointer(500, 100);
        const GeoPoint under = viewport.toGeo(pointer);
        viewport.zoomAt(pointer, 14.0, 5.0, 18.0);
        QVERIFY(near(viewport.toGeo(pointer), under));
        viewport.setZoom(99.0, 5.0, 18.0);
        QCOMPARE(viewport.zoom(), 18.0);
    }

    void panMovesTheMapWithThePointer()
    {
        MapViewport viewport = viewportAt(12.0);
        const GeoPoint grabbed = viewport.toGeo({100, 100});
        viewport.pan({30, -20});
        QVERIFY(near(viewport.toGeo({130, 80}), grabbed));
    }

    void coversTheViewWithTiles()
    {
        const MapViewport viewport = viewportAt(12.3);
        QRectF covered;
        const QList<TileId> tiles = viewport.visibleTiles(0, 15);
        for (const TileId& tile : tiles) {
            QCOMPARE(tile.zoom, 12);
            covered |= viewport.tileRect(tile);
        }
        QVERIFY(covered.contains(QRectF(0, 0, 640, 480)));
        QVERIFY(tiles.size() <= 20);
        QCOMPARE(viewport.visibleTiles(0, 10).first().zoom, 10); // the data ends at zoom 10
    }

    void paintsATile()
    {
        const QByteArray data =
            TestTiles::layer(QStringLiteral("water"), {{3, {{0, 0}, {4096, 0}, {4096, 2048}, {0, 2048}}, {{QStringLiteral("kind"), QStringLiteral("lake")}}}}) +
            TestTiles::layer(QStringLiteral("roads"), {{2, {{0, 3000}, {4096, 3000}},
                                                        {{QStringLiteral("kind"), QStringLiteral("major_road")},
                                                         {QStringLiteral("kind_detail"), QStringLiteral("primary")},
                                                         {QStringLiteral("name"), QStringLiteral("Mashtots Avenue")}}}});
        const PaintedTile tile = TilePainter::paint({14, 0, 0}, data);
        QCOMPARE(tile.image.size(), QSize(TilePainter::ImagePixels, TilePainter::ImagePixels));
        const QColor water = tile.image.pixelColor(256, 100);
        const QColor land = tile.image.pixelColor(256, 480);
        const QColor road = tile.image.pixelColor(256, 375);
        QVERIFY(water.blue() > water.red() + 20);
        QVERIFY(land != water && road != land);
        QCOMPARE(tile.labels.size(), 1);
        QCOMPARE(tile.labels.first().name.local, QStringLiteral("Mashtots Avenue"));
        QVERIFY(std::abs(tile.labels.first().angleDeg) < 1e-6);

        QCOMPARE(TilePainter::paint({14, 0, 0}, QByteArray(20, '\xff')).labels.size(), 0); // damaged: plain background
    }

    void showsAMapAndFollowsTheGlider()
    {
        QTemporaryDir dir;
        const QPointF world = WebMercator::toWorld(Center.latitudeDeg, Center.longitudeDeg) * (1 << 13);
        const QPoint at(static_cast<int>(world.x()), static_cast<int>(world.y()));
        const QByteArray lake = TestTiles::layer(QStringLiteral("water"), {{3, {{0, 0}, {4096, 0}, {4096, 4096}, {0, 4096}}, {{QStringLiteral("kind"), QStringLiteral("lake")}}}});
        QList<std::pair<QPoint, QByteArray>> tiles;
        for (int dx = -2; dx <= 2; ++dx) {
            for (int dy = -2; dy <= 2; ++dy)
                tiles.append({at + QPoint(dx, dy), lake});
        }
        QVERIFY(TestTiles::writeMbtiles(dir.filePath(QStringLiteral("m.mbtiles")), QStringLiteral("44.4,40.1,44.6,40.3"), 13, tiles));
        const auto catalog = DataCatalog::fromJson(R"({"version":1,"name":"M","bounds":[44.4,40.1,44.6,40.3],
            "home":{"lat":40.18,"lon":44.51},"layers":[{"id":"b","kind":"vectorTiles","path":"m.mbtiles"}]})", QDir(dir.path()));
        QVERIFY(catalog);

        VectorMapView view;
        view.resize(400, 300);
        view.loadCatalog(*catalog);
        QVERIFY(near(view.viewport().center(), Center));
        view.show();
        // Tiles are painted on worker threads and appear a moment later.
        QTRY_VERIFY_WITH_TIMEOUT(view.grab().toImage().pixelColor(30, 200).blue() > 210, 3000);

        SimulationState state;
        state.position = {40.2, 44.52, 1500.0};
        view.setState(state);
        QVERIFY(near(view.viewport().center(), state.position));
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        const auto lines = view.positionLines();
        QCOMPARE(lines.size(), 3);
        QCOMPARE(lines[0].second, QStringLiteral("40.20000° N"));
        QCOMPARE(lines[1].second, QStringLiteral("44.52000° E"));
        QCOMPARE(lines[2].second, QStringLiteral("1,500 m"));
        QTRY_VERIFY_WITH_TIMEOUT(view.grab().toImage().pixelColor(18, 104).lightness() > 235, 2000); // the box itself

        // Dragging looks elsewhere until the centre button is clicked.
        QTest::mousePress(&view, Qt::LeftButton, {}, {200, 150});
        QTest::mouseMove(&view, {260, 150});
        QTest::mouseRelease(&view, Qt::LeftButton, {}, {260, 150});
        QVERIFY(!view.isFollowing());
        const GeoPoint looked = view.viewport().center();
        state.position.latitudeDeg += 0.001;
        view.setState(state);
        QVERIFY(near(view.viewport().center(), looked));
        QTest::mouseClick(&view, Qt::LeftButton, {}, {view.width() - 28, 72});
        QVERIFY(view.isFollowing());
        QVERIFY(near(view.viewport().center(), state.position));

        std::optional<GeoPoint> target;
        view.setGoToHandler([&target](const GeoPoint& place) { target = place; });
        QTest::mouseDClick(&view, Qt::LeftButton, {}, {300, 80});
        QVERIFY(target);
        QVERIFY(target->longitudeDeg > state.position.longitudeDeg && target->latitudeDeg > state.position.latitudeDeg);
    }

    void searchesForPlaces()
    {
        QTemporaryDir dir;
        const QPointF world = WebMercator::toWorld(Center.latitudeDeg, Center.longitudeDeg) * (1 << 13);
        const QPoint at(static_cast<int>(world.x()), static_cast<int>(world.y()));
        const auto sight = [](const QString& name, QPoint where) {
            return TestTiles::Feature{1, {where}, {{QStringLiteral("name"), name}, {QStringLiteral("kind"), QStringLiteral("attraction")}}};
        };
        const QByteArray tile = TestTiles::layer(QStringLiteral("pois"), {sight(QStringLiteral("Old Tower"), {1000, 1000}), sight(QStringLiteral("Old Town Hall"), {3000, 3000})});
        QVERIFY(TestTiles::writeMbtiles(dir.filePath(QStringLiteral("m.mbtiles")), QStringLiteral("44.4,40.1,44.6,40.3"), 13, {{at, tile}}));
        const auto catalog = DataCatalog::fromJson(R"({"version":1,"name":"M","bounds":[44.4,40.1,44.6,40.3],
            "home":{"lat":40.18,"lon":44.51},"layers":[{"id":"b","kind":"vectorTiles","path":"m.mbtiles"}]})", QDir(dir.path()));
        QVERIFY(catalog);

        VectorMapView view;
        view.resize(400, 300);
        QList<std::optional<Place>> visits;
        view.setPlaceHandler([&visits](const std::optional<Place>& place) { visits.append(place); });
        view.loadCatalog(*catalog);
        view.show();
        view.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&view));
        QLineEdit* field = view.search()->field();
        QListWidget* list = view.search()->list();
        QVERIFY(!field->hasFocus()); // the arrow keys belong to the glider

        view.startSearch();
        QTRY_VERIFY(field->hasFocus());
        QTest::keyClicks(field, QStringLiteral("old"));
        QTRY_COMPARE_WITH_TIMEOUT(view.search()->matches().size(), 2, 5000); // also when the names come later
        QVERIFY(list->isVisible());
        QCOMPARE(list->currentRow(), 0);
        QTest::keyClick(field, Qt::Key_Down);
        QCOMPARE(list->currentRow(), 1);
        QTest::keyClick(field, Qt::Key_Down);
        QCOMPARE(list->currentRow(), 0); // around
        const QString first = view.search()->matches()[0].place.name.local;
        QTest::keyClick(field, Qt::Key_Return);
        QCOMPARE(visits.size(), 1);
        QCOMPARE(visits[0]->name.local, first);
        QCOMPARE(view.markedPlace()->name.local, first);
        QCOMPARE(field->text(), first);
        QVERIFY(!list->isVisible());
        QVERIFY(view.hasFocus());

        // Enter right after the last letter, before the list appears.
        view.startSearch();
        QTest::keyClicks(field, QStringLiteral("town"));
        QTest::keyClick(field, Qt::Key_Return);
        QCOMPARE(visits.size(), 2);
        QCOMPARE(visits[1]->name.local, QStringLiteral("Old Town Hall"));

        // A click chooses too; nothing found and Esc leave everything as it was.
        view.startSearch();
        QTest::keyClicks(field, QStringLiteral("tower"));
        QTRY_COMPARE(view.search()->matches().size(), 1);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualItemRect(list->item(0)).center());
        QCOMPARE(visits.size(), 3);
        QCOMPARE(field->text(), QStringLiteral("Old Tower"));
        view.startSearch();
        QTest::keyClicks(field, QStringLiteral("atlantis"));
        QTRY_COMPARE(list->count(), 1);
        QTest::keyClick(field, Qt::Key_Return);
        QTest::keyClick(field, Qt::Key_Escape);
        QCOMPARE(visits.size(), 3);
        QCOMPARE(field->text(), QStringLiteral("Old Tower"));
        QVERIFY(view.hasFocus());

        field->clear();
        QCOMPARE(visits.size(), 4);
        QVERIFY(!visits[3] && !view.markedPlace());
        view.loadCatalog(*catalog);
        QCOMPARE(visits.size(), 4); // the simulator loads the new map itself
    }

    void saysWhenTheMapIsMissing()
    {
        VectorMapView view;
        const auto catalog = DataCatalog::fromJson(R"({"version":1,"name":"M","bounds":[44.4,40.1,44.6,40.3],
            "layers":[{"id":"b","kind":"vectorTiles","path":"missing.mbtiles"}]})", QDir::temp());
        view.loadCatalog(*catalog);
        QCOMPARE(view.placeCount(), 0);
        QVERIFY(!view.grab().isNull());
    }
};

QTEST_MAIN(TestMap2d)
#include "tst_map2d.moc"
