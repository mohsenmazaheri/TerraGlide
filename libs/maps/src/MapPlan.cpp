// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/maps/MapPlan.h"

#include "Http.h"
#include "MapSources.h"
#include "terraglide/tiles/WebMercator.h"

#include <algorithm>
#include <cmath>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>

namespace TerraGlide {

namespace {

constexpr int BasemapZoom = 15;
constexpr double RegionPadLatitude = 0.25; // degrees around the city: the mountains on the horizon
constexpr double NorthernmostDeg = 80.0;
constexpr int FootprintZoom = 9;
constexpr int DaysToKeepTheList = 30;
constexpr double DegreesPerImagePixel = 0.0001;
constexpr double DegreesPerContextPixel = 0.0006;
constexpr double CellsPerDegree = 3600.0;
constexpr double ContextCellsPerDegree = 1200.0;

const QString BuildList = QStringLiteral("https://build-metadata.protomaps.dev/builds.json");
const QString Builds = QStringLiteral("https://build.protomaps.com/");
const QString Copernicus = QStringLiteral("https://copernicus-dem-30m.s3.amazonaws.com/");
const QString TerrainTiles = QStringLiteral("https://s3.amazonaws.com/elevation-tiles-prod/skadi/");
const QString SceneSearch = QStringLiteral("https://earth-search.aws.element84.com/v1/search");
const QString FootprintList =
    QStringLiteral("https://minedbuildings.z5.web.core.windows.net/global-buildings/dataset-links.csv");

double areaDeg2(const GeoBounds& b)
{
    return (b.east - b.west) * (b.north - b.south);
}

GeoBounds regionAround(const GeoBounds& city)
{
    const double pad = RegionPadLatitude / std::cos(city.center().latitudeDeg * 3.14159265358979 / 180.0);
    return {std::max(-180.0, city.west - pad), std::max(-85.0, city.south - RegionPadLatitude),
            std::min(180.0, city.east + pad), std::min(85.0, city.north + RegionPadLatitude)};
}

void findBasemap(Http& http, const GeoBounds& bounds, MapSources& sources)
{
    // The server keeps the builds of the last days only.
    QStringList builds;
    for (const QJsonValue& build : QJsonDocument::fromJson(http.get(QUrl(BuildList))).array())
        builds.append(build[QLatin1String("key")].toString());
    builds.sort();
    if (builds.isEmpty() || !builds.constLast().endsWith(QLatin1String(".pmtiles")))
        throw MapError(QStringLiteral("no Protomaps build found"));
    sources.basemap = QUrl(Builds + builds.constLast());

    const auto fetch = [&](const QList<Pmtiles::Part>& parts) {
        QList<Http::Range> ranges;
        for (const Pmtiles::Part& part : parts)
            ranges.append({sources.basemap, part.offset, part.length});
        QList<QByteArray> result(parts.size());
        http.getAll(ranges, [&result](qsizetype index, const QByteArray& data) { result[index] = data; });
        return result;
    };
    const auto header = Pmtiles::Header::read(fetch({{0, Pmtiles::Header::Size}}).constFirst());
    if (!header)
        throw MapError(QStringLiteral("the Protomaps build has an unknown format"));
    sources.basemapHeader = *header;
    sources.tiles = Pmtiles::locate(*header, bounds, BasemapZoom, fetch);
    if (sources.tiles.isEmpty())
        throw MapError(QStringLiteral("the 2D map has nothing here"), MapError::Kind::NoData);
}

void findElevation(Http& http, const GeoBounds& region, MapSources& sources)
{
    for (int south = static_cast<int>(std::floor(region.south)); south < region.north; ++south) {
        for (int west = static_cast<int>(std::floor(region.west)); west < region.east; ++west) {
            const QString ns = QStringLiteral("%1%2")
                                   .arg(QLatin1Char(south < 0 ? 'S' : 'N'))
                                   .arg(std::abs(south), 2, 10, QLatin1Char('0'));
            const QString ew = QStringLiteral("%1%2")
                                   .arg(QLatin1Char(west < 0 ? 'W' : 'E'))
                                   .arg(std::abs(west), 3, 10, QLatin1Char('0'));
            const QString id = QStringLiteral("Copernicus_DSM_COG_10_%1_00_%2_00_DEM").arg(ns, ew);
            ElevationCell cell{QUrl(Copernicus + id + QLatin1Char('/') + id + QStringLiteral(".tif")), 0,
                               south, west, true};
            auto bytes = http.size(cell.url);
            if (!bytes) { // the sea, or a country without Copernicus data such as Armenia
                cell.copernicus = false;
                cell.url = QUrl(TerrainTiles + ns + QLatin1Char('/') + ns + ew + QStringLiteral(".hgt.gz"));
                bytes = http.size(cell.url);
            }
            if (bytes) {
                cell.bytes = *bytes;
                sources.elevation.append(cell);
            }
        }
    }
    if (sources.elevation.isEmpty())
        throw MapError(QStringLiteral("no elevation data here"), MapError::Kind::NoData);
    // The two sources measure from slightly different sea levels; one map uses only one of them.
    if (std::any_of(sources.elevation.cbegin(), sources.elevation.cend(),
                    [](const ElevationCell& c) { return !c.copernicus; })) {
        QList<ElevationCell> cells;
        for (ElevationCell cell : std::as_const(sources.elevation)) {
            if (cell.copernicus) {
                const QString ns = QStringLiteral("%1%2")
                                       .arg(QLatin1Char(cell.south < 0 ? 'S' : 'N'))
                                       .arg(std::abs(cell.south), 2, 10, QLatin1Char('0'));
                const QString ew = QStringLiteral("%1%2")
                                       .arg(QLatin1Char(cell.west < 0 ? 'W' : 'E'))
                                       .arg(std::abs(cell.west), 3, 10, QLatin1Char('0'));
                const QUrl url(TerrainTiles + ns + QLatin1Char('/') + ns + ew + QStringLiteral(".hgt.gz"));
                const auto bytes = http.size(url);
                if (!bytes)
                    continue;
                cell = {url, *bytes, cell.south, cell.west, false};
            }
            cells.append(cell);
        }
        sources.elevation = cells;
    }
}

quint64 elevationBytes(const QList<ElevationCell>& cells, const GeoBounds& city, const GeoBounds& region)
{
    constexpr double Full = 0.75;
    constexpr double Half = 0.19; // the overview with half the resolution
    double bytes = 0.0;
    for (const ElevationCell& cell : cells) {
        const auto share = [&cell](const GeoBounds& area) {
            return std::max(0.0,
                            std::min(area.east, cell.west + 1.0) - std::max(area.west, double(cell.west))) *
                   std::max(0.0, std::min(area.north, cell.south + 1.0) -
                                     std::max(area.south, double(cell.south)));
        };
        bytes += static_cast<double>(cell.bytes) *
                 (cell.copernicus ? share(city) * Full + share(region) * Half : 1.0);
    }
    return static_cast<quint64>(bytes);
}

void findScenes(Http& http, const GeoBounds& city, const GeoBounds& region, MapSources& sources)
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QList<Scene> found;
    SceneChoice choice;
    for (const double clouds : {8.0, 40.0, 100.0}) { // first the clear days, then what there is
        const QJsonObject query{
            {QStringLiteral("collections"), QJsonArray{QStringLiteral("sentinel-2-c1-l2a")}},
            {QStringLiteral("bbox"), QJsonArray{region.west, region.south, region.east, region.north}},
            {QStringLiteral("datetime"),
             now.addMonths(-15).toString(Qt::ISODate) + QLatin1Char('/') + now.toString(Qt::ISODate)},
            {QStringLiteral("limit"), 100},
            {QStringLiteral("query"),
             QJsonObject{
                 {QStringLiteral("eo:cloud_cover"), QJsonObject{{QStringLiteral("lte"), clouds}}},
                 {QStringLiteral("s2:nodata_pixel_percentage"), QJsonObject{{QStringLiteral("lt"), 70}}}}},
            {QStringLiteral("sortby"),
             QJsonArray{QJsonObject{{QStringLiteral("field"), QStringLiteral("properties.eo:cloud_cover")},
                                    {QStringLiteral("direction"), QStringLiteral("asc")}}}},
        };
        const QByteArray answer =
            http.post(QUrl(SceneSearch), QJsonDocument(query).toJson(QJsonDocument::Compact));
        found += scenesFrom(QJsonDocument::fromJson(answer)[QLatin1String("features")].toArray());
        choice = chooseScenes(found, city, region);
        if (choice.cityCovered > 0.999 && choice.covered > 0.97)
            break;
    }
    if (choice.cityCovered < 0.5)
        throw MapError(QStringLiteral("no satellite images here"), MapError::Kind::NoData);
    sources.scenes = choice.scenes;
}

QByteArray footprintList(Http& http, const QString& cacheFolder)
{
    const QString file = QDir(cacheFolder).filePath(QStringLiteral("ms-buildings.csv"));
    const QFileInfo info(file);
    if (info.size() > 0 && info.lastModified().daysTo(QDateTime::currentDateTime()) < DaysToKeepTheList) {
        QFile cached(file);
        if (cached.open(QIODevice::ReadOnly))
            return cached.readAll();
    }
    const QUrl url(FootprintList);
    const quint64 size = http.size(url).value_or(0);
    constexpr quint64 PartSize = 1U << 20U;
    QList<Http::Range> ranges; // the server is slow for one connection
    for (quint64 at = 0; at < size; at += PartSize)
        ranges.append({url, at, std::min(PartSize, size - at)});
    QList<QByteArray> parts(ranges.size());
    http.getAll(ranges, [&parts](qsizetype index, const QByteArray& data) { parts[index] = data; });
    QByteArray list;
    for (const QByteArray& part : std::as_const(parts))
        list += part;
    QDir().mkpath(cacheFolder);
    QSaveFile output(file);
    if (output.open(QIODevice::WriteOnly) && output.write(list) == list.size())
        output.commit();
    return list;
}

/// "Location,QuadKey,Url,Size,UploadDate"; sizes look like "74.7KB".
void findBuildings(const QByteArray& list, const GeoBounds& bounds, MapSources& sources)
{
    const int count = 1 << FootprintZoom;
    const QPointF topLeft = WebMercator::toWorld(bounds.north, bounds.west);
    const QPointF bottomRight = WebMercator::toWorld(bounds.south, bounds.east);
    QSet<QByteArray> wanted;
    for (int x = int(topLeft.x() * count); x <= int(bottomRight.x() * count); ++x) {
        for (int y = int(topLeft.y() * count); y <= int(bottomRight.y() * count); ++y) {
            QByteArray key;
            for (int bit = FootprintZoom - 1; bit >= 0; --bit)
                key += static_cast<char>('0' + ((x >> bit) & 1) + 2 * ((y >> bit) & 1));
            wanted.insert(key);
        }
    }
    for (const QByteArray& line : list.split('\n')) {
        const QList<QByteArray> cells = line.trimmed().split(',');
        if (cells.size() < 4 || !wanted.contains(cells[1]))
            continue;
        const QByteArray& size = cells[3];
        const double unit = size.endsWith("GB")   ? 1 << 30
                            : size.endsWith("MB") ? 1 << 20
                            : size.endsWith("KB") ? 1 << 10
                                                  : 1;
        const double number = size.left(size.size() - (unit > 1 ? 2 : 1)).toDouble();
        const QUrl url(QString::fromUtf8(cells[2]));
        if (number > 0.0 && url.scheme() == QLatin1String("https"))
            sources.buildings.append({url, static_cast<quint64>(number * unit)});
    }
}

} // namespace

quint64 MapPlan::downloadBytes() const
{
    return basemapBytes + elevationBytes + imageryBytes + (withBuildings ? buildingsBytes : 0);
}

quint64 MapPlan::installedBytes() const
{
    // Measured on the maps of Yerevan and Tehran.
    constexpr double PerElevationCell = 3.2;
    constexpr double PerImagePixel = 0.6;
    constexpr double PerTileByte = 1.15;
    constexpr double PerFootprintByte = 0.12;
    const double city = areaDeg2(bounds);
    const double wide = areaDeg2(region);
    double bytes = static_cast<double>(basemapBytes) * PerTileByte;
    bytes += PerElevationCell *
             (city * CellsPerDegree * CellsPerDegree + wide * ContextCellsPerDegree * ContextCellsPerDegree);
    bytes += PerImagePixel * (city / (DegreesPerImagePixel * DegreesPerImagePixel) +
                              wide / (DegreesPerContextPixel * DegreesPerContextPixel));
    if (withBuildings)
        bytes +=
            static_cast<double>(basemapBytes) * 0.4 + static_cast<double>(buildingsBytes) * PerFootprintByte;
    return static_cast<quint64>(bytes);
}

quint64 MapPlan::workBytes() const
{
    constexpr quint64 Reserve = 200U << 20U; // GDAL writes uncompressed copies first
    return installedBytes() * 2 + (withBuildings ? buildingsBytes : 0) + Reserve;
}

MapPlan planMap(const MapArea& area, MapSize size, const QString& cacheFolder,
                const std::atomic_bool& cancelled)
{
    if (!area.center.isValid() || std::abs(area.center.latitudeDeg) > NorthernmostDeg)
        throw MapError(QStringLiteral("there are no satellite images this close to the pole"),
                       MapError::Kind::NoData);
    MapPlan plan;
    plan.area = area;
    plan.size = size;
    plan.bounds = boundsAround(area.center, size);
    plan.region = regionAround(plan.bounds);
    Http http(cancelled);
    auto sources = std::make_shared<MapSources>();
    findBasemap(http, plan.bounds, *sources);
    findElevation(http, plan.region, *sources);
    findScenes(http, plan.bounds, plan.region, *sources);
    findBuildings(footprintList(http, cacheFolder), plan.bounds, *sources);
    for (const Pmtiles::Located& tile : std::as_const(sources->tiles))
        plan.basemapBytes += tile.length;
    plan.elevationBytes = elevationBytes(sources->elevation, plan.bounds, plan.region);
    plan.imageryBytes = imageBytes(sources->scenes, plan.bounds, plan.region);
    for (const MapSources::Footprints& file : std::as_const(sources->buildings))
        plan.buildingsBytes += file.bytes;
    plan.sources = sources;
    return plan;
}

} // namespace TerraGlide
