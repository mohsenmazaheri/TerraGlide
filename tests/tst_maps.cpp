// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "AiHelper.h"
#include "BuildingMerge.h"
#include "Http.h"
#include "MbtilesWriter.h"
#include "PlaceSearch.h"
#include "Pmtiles.h"
#include "Scenes.h"
#include "terraglide/maps/MapService.h"
#include "terraglide/maps/MapStore.h"
#include "terraglide/tiles/MbtilesReader.h"
#include "terraglide/tiles/VectorTile.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

using namespace TerraGlide;

namespace {

void writeFile(const QString& path, const QByteArray& data)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(data);
}

/// A map as the program installs it, with one tiny file.
void addMap(const MapStore& store, const QString& id)
{
    writeFile(store.folder(id) + QStringLiteral("/basemap.mbtiles"), "tiles");
    writeFile(
        store.folder(id) + QStringLiteral("/catalog.json"),
        R"({"version": 1, "name": "Shiraz", "names": {"en": "Shiraz", "fa": "شیراز"}, "bounds": [52.4, 29.5, 52.7, 29.8],
                  "home": {"lat": 29.6, "lon": 52.5, "alt": 1700},
                  "layers": [{"id": "basemap", "kind": "vectorTiles", "path": "basemap.mbtiles", "attribution": "OSM"}]})");
}

/// Answers GET requests for one file, with ranges. The first answer breaks off in the middle.
class FileServer : public QTcpServer
{
public:
    explicit FileServer(const QByteArray& data) : m_data(data)
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket* socket = nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                const QByteArray request = socket->readAll();
                ++requests;
                qsizetype first = 0;
                qsizetype last = m_data.size() - 1;
                const qsizetype range = request.toLower().indexOf("range: bytes=");
                if (range >= 0) {
                    const QList<QByteArray> ends =
                        request.mid(range + 13, request.indexOf('\r', range) - range - 13).split('-');
                    first = ends[0].toLongLong();
                    if (!ends[1].isEmpty())
                        last = ends[1].toLongLong();
                }
                const QByteArray body = m_data.mid(first, last - first + 1);
                socket->write((range >= 0 ? "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes " +
                                                QByteArray::number(first) + '-' + QByteArray::number(last) +
                                                '/' + QByteArray::number(m_data.size())
                                          : QByteArray("HTTP/1.1 200 OK")) +
                              "\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) +
                              "\r\n\r\n");
                socket->write(breakFirst && requests == 1 ? body.left(body.size() / 2) : body);
                socket->disconnectFromHost();
            });
        });
    }
    [[nodiscard]] QUrl url() const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/file").arg(serverPort()));
    }
    int requests = 0;
    bool breakFirst = false;

private:
    QByteArray m_data;
};

QByteArray varint(quint64 value)
{
    QByteArray out;
    for (; value > 127; value >>= 7U)
        out += static_cast<char>((value & 127U) | 128U);
    return out + static_cast<char>(value);
}

/// Ids, run lengths, lengths and offsets as PMTiles stores them.
QByteArray directory(const QList<Pmtiles::Entry>& entries)
{
    QByteArray out = varint(static_cast<quint64>(entries.size()));
    quint64 last = 0;
    for (const auto& e : entries) {
        out += varint(e.tileId - last);
        last = e.tileId;
    }
    for (const auto& e : entries)
        out += varint(e.runLength);
    for (const auto& e : entries)
        out += varint(e.length);
    for (const auto& e : entries)
        out += varint(e.offset + 1);
    return out;
}

Scene scene(double west, double south, double east, double north, double clouds,
            const QString& date = QStringLiteral("2026-07-01"))
{
    Scene s;
    s.image = QUrl(QStringLiteral("https://example.com/%1.tif").arg(clouds));
    s.bytes = 200'000'000;
    s.cloudPercent = clouds;
    s.date = QDate::fromString(date, Qt::ISODate);
    s.footprint = {{west, south}, {east, south}, {east, north}, {west, north}, {west, south}};
    return s;
}

} // namespace

class TestMaps : public QObject
{
    Q_OBJECT

private slots:
    void sizesFitThePlace()
    {
        const GeoPoint gyumri{40.79, 43.845, 0.0};
        const GeoBounds small = boundsAround(gyumri, MapSize::Small);
        QVERIFY(small.isValid());
        QVERIFY(std::abs(small.north - small.south - 16.0 / 111.32) < 1e-6);
        QVERIFY(small.east - small.west > small.north - small.south); // degrees of longitude are shorter
        QCOMPARE(sizeFor({{}, {}, {}, gyumri, {43.7834, 40.7283, 43.8837, 40.8415}}), MapSize::Small);
        QCOMPARE(sizeFor({{}, {}, {}, {32.657, 51.675, 0.0}, {51.5256, 32.5046, 51.8654, 32.8204}}),
                 MapSize::Large);
        QCOMPARE(sizeFor({{}, {}, {}, {40.0, 45.0, 0.0}, {43.0, 38.0, 47.0, 42.0}}),
                 MapSize::Large); // a whole country
    }

    void numbersTilesLikePmtiles()
    {
        // From the PMTiles specification.
        QCOMPARE(Pmtiles::idOf({0, 0, 0}), 0U);
        QCOMPARE(Pmtiles::idOf({1, 0, 0}), 1U);
        QCOMPARE(Pmtiles::idOf({1, 0, 1}), 2U);
        QCOMPARE(Pmtiles::idOf({1, 1, 1}), 3U);
        QCOMPARE(Pmtiles::idOf({1, 1, 0}), 4U);
        QCOMPARE(Pmtiles::idOf({2, 0, 0}), 5U);
        QCOMPARE(Pmtiles::idOf({12, 3423, 1763}), 19078479U);
    }

    void findsTilesInNestedDirectories()
    {
        // World tile in the root; all of zoom 1 in a leaf, where two tiles share their data.
        const QByteArray leaf = directory({{1, 100, 10, 1}, {2, 110, 20, 2}});
        const QByteArray root = directory({{0, 0, 100, 1}, {1, 0, static_cast<quint64>(leaf.size()), 0}});
        Pmtiles::Header header;
        header.rootOffset = 127;
        header.rootLength = static_cast<quint64>(root.size());
        header.leavesOffset = 1000;
        header.dataOffset = 5000;
        header.maximumZoom = 1;
        const auto fetch = [&](const QList<Pmtiles::Part>& parts) {
            QList<QByteArray> data;
            for (const auto& part : parts)
                data.append(part.offset == 127 ? root : leaf);
            return data;
        };
        const auto tiles = Pmtiles::locate(header, {-170, -80, 170, 80}, 15, fetch);
        QCOMPARE(tiles.size(), 4); // zoom 0 and three of zoom 1; the fourth is empty sea
        QCOMPARE(tiles[0].offset, 5000U);
        QCOMPARE(tiles[1].offset, 5100U);
        QCOMPARE(tiles[2].offset, 5110U);
        QCOMPARE(tiles[3].offset, 5110U);
        QVERIFY(Pmtiles::readDirectory(QByteArray("\xff\xff\xff\x01", 4)).isEmpty()); // damaged
        QVERIFY(!Pmtiles::Header::read("PMTiles"));
    }

    void choosesClearImages()
    {
        const GeoBounds city{51.4, 32.4, 51.8, 32.8};
        const GeoBounds region{51.0, 32.0, 52.2, 33.2};
        const QList<Scene> all{scene(50.5, 31.5, 52.5, 33.5, 30.0), scene(50.5, 31.5, 52.5, 33.5, 1.0),
                               scene(51.0, 32.0, 51.6, 33.2, 0.0), scene(10.0, 32.0, 12.0, 33.2, 0.0)};
        const SceneChoice choice = chooseScenes(all, city, region);
        QCOMPARE(choice.scenes.size(), 1); // one clear image shows it all
        QCOMPARE(choice.scenes[0].cloudPercent, 1.0);
        QCOMPARE(choice.covered, 1.0);
        QCOMPARE(choice.cityCovered, 1.0);
        QVERIFY(chooseScenes({}, city, region).scenes.isEmpty());
        const quint64 bytes = imageBytes(choice.scenes, city, region);
        QVERIFY(bytes > 5'000'000 && bytes < 20'000'000);
    }

    void readsImageLists()
    {
        const auto features =
            QJsonDocument::fromJson(
                QByteArray(R"([{"properties": {"datetime": "2026-07-01T07:24:14Z", "eo:cloud_cover": 2.5},
            "geometry": {"type": "Polygon", "coordinates": [[[51, 32], [52, 32], [52, 33], [51, 33], [51, 32]]]},
            "assets": {"visual": {"href": "https:SLASHexample.com/a.tif", "file:size": 1000}}},
            {"properties": {}, "assets": {"visual": {"href": "http:SLASHexample.com/b.tif", "file:size": 1000}}}])")
                    .replace("SLASH", "//")) // moc takes them for a comment
                .array();
        const QList<Scene> scenes = scenesFrom(features);
        QCOMPARE(scenes.size(), 1);
        QCOMPARE(scenes[0].date, QDate(2026, 7, 1));
        QCOMPARE(scenes[0].footprint.size(), 5);
    }

    void readsPlaces()
    {
        auto found = PlaceSearch::readPhoton(R"({"features": [
            {"geometry": {"coordinates": [43.8453, 40.7870]}, "properties": {"osm_type": "R", "osm_id": 7814501, "osm_key": "place", "name": "Gyumri",
             "state": "Shirak", "country": "Armenia", "extent": [43.78, 40.84, 43.88, 40.72]}},
            {"geometry": {"coordinates": [43.8450, 40.7871]}, "properties": {"osm_type": "W", "osm_id": 1, "osm_key": "boundary", "name": "Gyumri"}},
            {"geometry": {"coordinates": [43.836, 40.786]}, "properties": {"osm_type": "W", "osm_id": 2, "osm_key": "leisure", "name": "Gyumri Central Park"}}]})");
        QCOMPARE(found.size(), 1); // no park, and the municipality is the same place
        QCOMPARE(found[0].osmId, QStringLiteral("R7814501"));
        QCOMPARE(found[0].area.region, QStringLiteral("Shirak, Armenia"));
        QCOMPARE(found[0].area.bounds.south, 40.72);
        PlaceSearch::addNames(
            found,
            R"([{"osm_type": "relation", "osm_id": 7814501, "namedetails": {"name:hy": "Գյումրի", "name:fa": "گیومری"},
                                         "address": {"city": "گیومری", "state": "استان شیراک", "country": "ارمنستان"}}])",
            QStringLiteral("fa"));
        QCOMPARE(found[0].area.name, QStringLiteral("گیومری"));
        QCOMPARE(found[0].area.region, QStringLiteral("استان شیراک، ارمنستان"));
        QCOMPARE(found[0].area.names.value(QStringLiteral("en")), QStringLiteral("Gyumri"));
        QCOMPARE(found[0].area.names.value(QStringLiteral("hy")), QStringLiteral("Գյումրի"));
        QVERIFY(PlaceSearch::readPhoton("<html>").isEmpty());
    }

    void readsTheAnswerOfTheAi()
    {
        const auto answer = [](const QByteArray& content) {
            return QJsonDocument(
                       QJsonObject{{QStringLiteral("choices"),
                                    QJsonArray{QJsonObject{{QStringLiteral("message"),
                                                            QJsonObject{{QStringLiteral("content"),
                                                                         QString::fromUtf8(content)}}}}}}})
                .toJson();
        };
        QCOMPARE(
            AiHelper::readAnswer(answer(
                R"({"places": [{"city": "Paris", "country": "France"}, {"city": "Paris", "country": "France"},
                                                            {"city": "Monaco", "country": "Monaco"}]})")),
            QStringList({QStringLiteral("Paris, France"), QStringLiteral("Monaco")}));
        QVERIFY(AiHelper::readAnswer(answer("I do not know")).isEmpty());
        QVERIFY(AiHelper::readAnswer({}).isEmpty());
        QTemporaryDir folder;
        QVERIFY(!AiHelper(folder.path()).isInstalled());
    }

    void continuesBrokenDownloads()
    {
        QByteArray data;
        for (int i = 0; i < 300'000; ++i)
            data += static_cast<char>(i * 7 % 251);
        FileServer server(data);
        server.breakFirst = true;
        QTemporaryDir folder;
        std::atomic_bool cancelled = false;
        Http http(cancelled);
        const QString file = folder.filePath(QStringLiteral("file"));
        quint64 last = 0;
        http.download(server.url(), file, static_cast<quint64>(data.size()),
                      [&last](quint64 done) { last = done; });
        QCOMPARE(server.requests, 2);
        QCOMPARE(last, static_cast<quint64>(data.size()));
        QFile result(file);
        QVERIFY(result.open(QIODevice::ReadOnly));
        QCOMPARE(result.readAll(), data);

        QList<QByteArray> parts(3);
        http.getAll({{server.url(), 0, 10}, {server.url(), 1000, 50}, {server.url(), 299'990, 10}},
                    [&parts](qsizetype index, const QByteArray& part) { parts[index] = part; });
        QCOMPARE(parts, QList<QByteArray>({data.first(10), data.mid(1000, 50), data.last(10)}));
        cancelled = true;
        QVERIFY_THROWS_EXCEPTION(MapCancelled, (void)http.get(server.url()));
    }

    void mergesBuildings()
    {
        // One OpenStreetMap house in tile 15/21056/13217, and three footprints: the same house, a new one, a
        // shed.
        QTemporaryDir folder;
        const QString basemap = folder.filePath(QStringLiteral("basemap.mbtiles"));
        const GeoBounds bounds{51.32, 32.60, 51.36, 32.64};
        const auto footprint = [](double lon, double lat, double size, double height) {
            return QStringLiteral(
                       R"({"type": "Feature", "properties": {"height": %5}, "geometry": {"type": "Polygon",
                "coordinates": [[[%1, %2], [%3, %2], [%3, %4], [%1, %4], [%1, %2]]]}})")
                       .arg(lon, 0, 'f', 6)
                       .arg(lat, 0, 'f', 6)
                       .arg(lon + size, 0, 'f', 6)
                       .arg(lat + size, 0, 'f', 6)
                       .arg(height)
                       .remove(QLatin1Char('\n'))
                       .toUtf8() +
                   '\n';
        };
        const QString first = folder.filePath(QStringLiteral("first.gz"));
        writeFile(first, gzip(footprint(51.3400, 32.6200, 0.0003, 9.0)));
        {
            MbtilesWriter empty(basemap, {{QStringLiteral("format"), QStringLiteral("pbf")}});
            empty.finish();
        }
        const QString houses = folder.filePath(QStringLiteral("houses.mbtiles"));
        QCOMPARE(mergeBuildings(basemap, {first}, bounds, houses, [] {}).added, 1);

        const QString second = folder.filePath(QStringLiteral("second.gz"));
        writeFile(second,
                  gzip(footprint(51.34002, 32.62002, 0.0003, -1.0) +
                       footprint(51.3410, 32.6200, 0.0003, -1.0) +
                       footprint(51.3420, 32.6200, 0.00002, -1.0) + footprint(53.0, 32.62, 0.0003, -1.0)));
        const QString result = folder.filePath(QStringLiteral("result.mbtiles"));
        const MergedBuildings merged = mergeBuildings(houses, {second}, bounds, result, [] {});
        QCOMPARE(merged.fromOpenStreetMap, 1);
        QCOMPARE(merged.added, 1); // the same house again, the shed and the one far away are left out

        MbtilesReader reader;
        QVERIFY(reader.open(result));
        int count = 0;
        double height = 0.0;
        reader.forEachTile(15, [&](int, int, const QByteArray& data) {
            const auto tile = VectorTile::decode(MbtilesReader::gunzip(data));
            QVERIFY(tile);
            for (const TileFeature& feature : tile->layer(QStringLiteral("buildings"))->features) {
                ++count;
                height = std::max(height, feature.tags.value(QStringLiteral("height")).toDouble());
            }
        });
        QCOMPARE(count, 2);
        QCOMPARE(height, 9.0);
    }

    void keepsTheListOfMaps()
    {
        QTemporaryDir root;
        MapStore store(root.path());
        QVERIFY(store.maps().isEmpty());
        QCOMPARE(store.newId(QStringLiteral("Chamonix-Mont-Blanc")), QStringLiteral("chamonix-mont-blanc"));
        QCOMPARE(store.newId(QStringLiteral("Zürich")), QStringLiteral("zurich"));
        QCOMPARE(store.newId(QStringLiteral("Tehran")), QStringLiteral("map-tehran")); // built in
        QCOMPARE(store.newId(QStringLiteral("CON")), QStringLiteral("map-con"));
        QCOMPARE(store.newId(QStringLiteral("شیراز")), QStringLiteral("map"));

        addMap(store, QStringLiteral("shiraz"));
        QCOMPARE(store.newId(QStringLiteral("Shiraz")), QStringLiteral("shiraz-2"));
        addMap(store, QStringLiteral("broken"));
        QVERIFY(QFile::remove(store.folder(QStringLiteral("broken")) + QStringLiteral("/basemap.mbtiles")));
        const auto maps = store.maps();
        QCOMPARE(maps.size(), 1); // the incomplete one is not offered
        QCOMPARE(maps[0].id, QStringLiteral("shiraz"));
        QCOMPARE(maps[0].catalog.name(QStringLiteral("fa")), QStringLiteral("شیراز"));
        QVERIFY(maps[0].bytes > 100);
        QVERIFY(store.freeBytes() > 0);
    }

    void removesOnlyItsOwnMaps()
    {
        QTemporaryDir root;
        MapStore store(root.filePath(QStringLiteral("maps")));
        addMap(store, QStringLiteral("shiraz"));
        addMap(store, QStringLiteral("tabriz"));
        const QString other = root.filePath(QStringLiteral("letter.txt"));
        writeFile(other, "do not touch");
        for (const char* bad : {"", ".", "..", "../letter.txt", "shiraz/..", "nowhere", "SHIRAZ/../.."})
            QVERIFY(!store.remove(QLatin1String(bad)));
        QVERIFY(QFile::exists(other));
        QCOMPARE(store.maps().size(), 2);
        QVERIFY(store.remove(QStringLiteral("shiraz")));
        QVERIFY(!QFile::exists(store.folder(QStringLiteral("shiraz"))));
        QCOMPARE(store.maps().size(), 1);
        QCOMPARE(store.maps()[0].id, QStringLiteral("tabriz"));

#ifdef Q_OS_WIN // where open files cannot be deleted
        addMap(store, QStringLiteral("qom"));
        QFile open(store.folder(QStringLiteral("qom")) + QStringLiteral("/basemap.mbtiles"));
        QVERIFY(open.open(QIODevice::ReadOnly));
        QVERIFY(!store.remove(QStringLiteral("qom")));
        QCOMPARE(store.maps().size(), 1);
        open.close();
        store.tidy();
        QVERIFY(!QFile::exists(store.folder(QStringLiteral("qom"))));
#endif

        // A map that was removed while a file was open disappears from the list and is deleted later.
        writeFile(store.folder(QStringLiteral("tabriz")) + QStringLiteral("/removed"), {});
        QVERIFY(store.maps().isEmpty());
        writeFile(store.workFolder(QStringLiteral("rasht")) + QStringLiteral("/dem.tif"), "half");
        writeFile(store.workFolder(QStringLiteral("yazd")) + QStringLiteral("/dem.tif"), "half");
        QLockFile busy(store.workFolder(QStringLiteral("yazd")) + QStringLiteral("/work.lock"));
        QVERIFY(busy.tryLock());
        writeFile(store.root() + QStringLiteral("/My Files/notes.txt"), "keep");
        store.tidy();
        QVERIFY(!QFile::exists(store.folder(QStringLiteral("tabriz"))));
        QVERIFY(!QFile::exists(store.workFolder(QStringLiteral("rasht"))));
        QVERIFY(QFile::exists(store.workFolder(QStringLiteral("yazd")) +
                              QStringLiteral("/dem.tif"))); // another window works on it
        QVERIFY(QFile::exists(store.root() + QStringLiteral("/My Files/notes.txt")));
    }

    /// Uses the real servers: TG_ONLINE="Gyumri" finds and plans the place, with TG_INSTALL=1 installs it
    /// under TG_MAPS_DIR. TG_AI_INSTALL=1 gets the AI helper first. Not part of the normal run.
    void online()
    {
        const QStringList names =
            qEnvironmentVariable("TG_ONLINE").split(QLatin1Char(';'), Qt::SkipEmptyParts);
        if (names.isEmpty())
            QSKIP("set TG_ONLINE to the name of a place");
        MapService service(MapStore::defaultRoot(), MapService::defaultAiFolder());
        connect(&service, &MapService::failed, this,
                [](MapService::Failure kind, const QString& details) { qWarning() << kind << details; });
        QSignalSpy found(&service, &MapService::placesFound);
        QSignalSpy planned(&service, &MapService::planned);
        QSignalSpy installed(&service, &MapService::installed);
        if (qEnvironmentVariableIsSet("TG_AI_INSTALL")) {
            QSignalSpy ready(&service, &MapService::aiInstalled);
            service.installAi();
            QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 3600000);
        }
        qInfo() << "AI helper:" << service.hasAi();
        QElapsedTimer clock;
        constexpr double MB = 1e6;
        for (const QString& name : names) {
            clock.start();
            found.clear();
            planned.clear();
            service.search(name, QStringLiteral("fa"));
            QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 60000);
            const auto places = found[0][0].value<QList<MapArea>>();
            for (const MapArea& place : places)
                qInfo().noquote() << place.name << "|" << place.region << "|" << place.names
                                  << place.center.latitudeDeg << place.center.longitudeDeg;
            qInfo() << "suggested by the AI:" << found[0][1].toInt() << "after" << clock.restart() / 1000.0
                    << "s";
            if (places.isEmpty() || qEnvironmentVariableIsSet("TG_SEARCH_ONLY"))
                continue;
            service.plan(places[0], sizeFor(places[0]));
            QTRY_COMPARE_WITH_TIMEOUT(planned.size(), 1, 90000);
            auto plan = planned[0][0].value<MapPlan>();
            plan.withBuildings = plan.buildingsBytes > 0;
            qInfo() << "size" << sideKm(plan.size) << "km; MB: 2D" << double(plan.basemapBytes) / MB
                    << "elevation" << double(plan.elevationBytes) / MB << "images"
                    << double(plan.imageryBytes) / MB << "buildings" << double(plan.buildingsBytes) / MB
                    << "all" << double(plan.downloadBytes()) / MB << "installed"
                    << double(plan.installedBytes()) / MB << "after" << clock.restart() / 1000.0 << "s";
            if (!qEnvironmentVariableIsSet("TG_INSTALL"))
                continue;
            installed.clear();
            service.install(plan);
            QTRY_COMPARE_WITH_TIMEOUT(installed.size(), 1, 600000);
            for (const InstalledMap& map : service.store().maps()) {
                if (map.id == installed[0][0].toString())
                    qInfo() << map.id << "MB on the disk:" << double(map.bytes) / MB << "after"
                            << clock.restart() / 1000.0 << "s";
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestMaps)
#include "tst_maps.moc"
