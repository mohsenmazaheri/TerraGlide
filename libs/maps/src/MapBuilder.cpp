// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/maps/MapBuilder.h"

#include "BuildingMerge.h"
#include "Http.h"
#include "MapSources.h"
#include "MbtilesWriter.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QNetworkProxyFactory>
#include <QSaveFile>

#ifdef TG_HAVE_GDAL
#include <cpl_conv.h>
#include <cpl_error.h>
#include <cpl_string.h>
#include <gdal.h>
#include <gdal_utils.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace TerraGlide {

namespace {

constexpr double StartHeightM = 200.0; ///< above the ground
constexpr quint64 LargestGap = 24U << 10U;
constexpr quint64 LargestRange = 2U << 20U;

/// Turns the progress of single steps into progress of the whole.
class Work
{
public:
    Work(const MapPlan& plan, const BuildProgress& progress, const std::atomic_bool& cancelled)
        : m_progress(progress), m_cancelled(cancelled)
    {
        // Reading and drawing the images takes longer than their size tells.
        m_parts = {double(plan.basemapBytes), double(plan.elevationBytes) + 5e6,
                   double(plan.imageryBytes) * 1.5 + 5e6,
                   plan.withBuildings ? double(plan.buildingsBytes) * 1.5 + 5e6 : 0.0};
    }
    void report(BuildStep step, double done) const
    {
        check();
        double before = 0.0;
        double all = 0.0;
        for (size_t i = 0; i < m_parts.size(); ++i) {
            before += i < static_cast<size_t>(step) ? m_parts[i] : 0.0;
            all += m_parts[i];
        }
        m_progress(step, (before + m_parts[static_cast<size_t>(step)] * std::clamp(done, 0.0, 1.0)) / all);
    }
    void check() const
    {
        if (m_cancelled)
            throw MapCancelled();
    }
    [[nodiscard]] bool cancelled() const { return m_cancelled; }

private:
    const BuildProgress& m_progress;
    const std::atomic_bool& m_cancelled;
    std::array<double, 4> m_parts{};
};

QString boundsText(const GeoBounds& b)
{
    return QStringLiteral("%1,%2,%3,%4")
        .arg(b.west, 0, 'f', 6)
        .arg(b.south, 0, 'f', 6)
        .arg(b.east, 0, 'f', 6)
        .arg(b.north, 0, 'f', 6);
}

void downloadBasemap(Http& http, const MapPlan& plan, const QString& file, const Work& work)
{
    const MapSources& sources = *plan.sources;
    int maximumZoom = 0;
    for (const Pmtiles::Located& tile : sources.tiles)
        maximumZoom = std::max(maximumZoom, tile.tile.zoom);
    MbtilesWriter writer(
        file, {{QStringLiteral("name"), QStringLiteral("Protomaps Basemap")},
               {QStringLiteral("format"), QStringLiteral("pbf")},
               {QStringLiteral("type"), QStringLiteral("baselayer")},
               {QStringLiteral("attribution"), QStringLiteral("© OpenStreetMap contributors, Protomaps")},
               {QStringLiteral("bounds"), boundsText(plan.bounds)},
               {QStringLiteral("minzoom"), QString::number(sources.basemapHeader.minimumZoom)},
               {QStringLiteral("maxzoom"), QString::number(maximumZoom)}});

    // Tiles that lie close together in the archive are read in one go.
    struct Group
    {
        qsizetype first = 0;
        qsizetype count = 0;
    };
    QList<Group> groups;
    QList<Http::Range> ranges;
    for (qsizetype i = 0; i < sources.tiles.size(); ++i) {
        const Pmtiles::Located& tile = sources.tiles[i];
        if (!ranges.isEmpty()) {
            Http::Range& range = ranges.last();
            const quint64 end = range.offset + range.length;
            const quint64 newEnd = std::max(end, tile.offset + tile.length);
            if (tile.offset <= end + LargestGap && newEnd - range.offset <= LargestRange) {
                range.length = newEnd - range.offset;
                ++groups.last().count;
                continue;
            }
        }
        ranges.append({sources.basemap, tile.offset, tile.length});
        groups.append({i, 1});
    }
    qsizetype done = 0;
    http.getAll(ranges, [&](qsizetype index, const QByteArray& data) {
        for (qsizetype i = groups[index].first; i < groups[index].first + groups[index].count; ++i) {
            const Pmtiles::Located& tile = sources.tiles[i];
            const QByteArray content = data.mid(static_cast<qsizetype>(tile.offset - ranges[index].offset),
                                                static_cast<qsizetype>(tile.length));
            writer.add(tile.tile, sources.basemapHeader.gzippedTiles ? content : gzip(content));
        }
        done += groups[index].count;
        work.report(BuildStep::Basemap, double(done) / double(sources.tiles.size()));
    });
    writer.finish();
}

#ifdef TG_HAVE_GDAL

/// Settings of GDAL for this thread, for reading parts of remote files.
class RemoteReading
{
public:
    RemoteReading()
    {
        for (const auto& [key, value] : Settings)
            CPLSetThreadLocalConfigOption(key, value);
        CPLSetThreadLocalConfigOption("GDAL_HTTP_USERAGENT", Http::userAgent().constData());
        const auto proxies = QNetworkProxyFactory::systemProxyForQuery(
            QNetworkProxyQuery(QUrl(QStringLiteral("https://amazonaws.com/"))));
        if (!proxies.isEmpty() && proxies.constFirst().type() == QNetworkProxy::HttpProxy) {
            const QString proxy =
                QStringLiteral("%1:%2").arg(proxies.constFirst().hostName()).arg(proxies.constFirst().port());
            CPLSetThreadLocalConfigOption("GDAL_HTTP_PROXY", proxy.toUtf8().constData());
        }
        CPLPushErrorHandler(CPLQuietErrorHandler);
    }
    ~RemoteReading()
    {
        CPLPopErrorHandler();
        for (const auto& [key, value] : Settings)
            CPLSetThreadLocalConfigOption(key, nullptr);
        CPLSetThreadLocalConfigOption("GDAL_HTTP_USERAGENT", nullptr);
        CPLSetThreadLocalConfigOption("GDAL_HTTP_PROXY", nullptr);
    }
    RemoteReading(const RemoteReading&) = delete;
    RemoteReading& operator=(const RemoteReading&) = delete;

private:
    static constexpr std::array<std::pair<const char*, const char*>, 8> Settings{{
        {"GDAL_DISABLE_READDIR_ON_OPEN", "EMPTY_DIR"},
        {"GDAL_HTTP_MAX_RETRY", "6"},
        {"GDAL_HTTP_RETRY_DELAY", "2"},
        {"GDAL_HTTP_TIMEOUT", "40"},
        {"GDAL_HTTP_CONNECTTIMEOUT", "20"},
        {"GDAL_HTTP_MULTIRANGE", "YES"},
        {"CPL_VSIL_GZIP_WRITE_PROPERTIES", "NO"}, // leaves no files behind
        {"GDAL_HTTP_USE_CAPI_STORE", "YES"},      // Windows: the certificates of the system
    }};
};

struct WarpProgress
{
    const Work* work = nullptr;
    BuildStep step = BuildStep::Elevation;
    double from = 0.0;
    double to = 1.0;
};

int CPL_STDCALL onWarpProgress(double done, const char*, void* data)
{
    const auto& progress = *static_cast<const WarpProgress*>(data);
    if (progress.work->cancelled())
        return FALSE;
    progress.work->report(progress.step, progress.from + (progress.to - progress.from) * done);
    return TRUE;
}

void warp(const QStringList& sources, const QString& file, const GeoBounds& bounds,
          const QStringList& options, WarpProgress progress)
{
    std::vector<GDALDatasetH> inputs;
    const auto closeInputs = [&inputs] {
        for (const GDALDatasetH input : inputs)
            GDALClose(input);
    };
    for (const QString& source : sources) {
        progress.work->check();
        const GDALDatasetH input = GDALOpenEx(source.toUtf8().constData(), GDAL_OF_RASTER | GDAL_OF_READONLY,
                                              nullptr, nullptr, nullptr);
        if (!input) {
            const QString reason = QString::fromUtf8(CPLGetLastErrorMsg());
            closeInputs();
            throw MapError(
                QStringLiteral("cannot read %1: %2").arg(source.section(QLatin1Char('/'), -1), reason),
                MapError::Kind::Network);
        }
        inputs.push_back(input);
    }
    QStringList all{QStringLiteral("-overwrite"), QStringLiteral("-te")};
    for (const double value : {bounds.west, bounds.south, bounds.east, bounds.north})
        all.append(QString::number(value, 'f', 8));
    all += {QStringLiteral("-te_srs"),   QStringLiteral("EPSG:4326"),     QStringLiteral("-t_srs"),
            QStringLiteral("EPSG:4326"), QStringLiteral("-of"),           QStringLiteral("COG"),
            QStringLiteral("-co"),       QStringLiteral("OVERVIEWS=AUTO")};
    all += options;
    char** arguments = nullptr;
    for (const QString& option : std::as_const(all))
        arguments = CSLAddString(arguments, option.toUtf8().constData());
    GDALWarpAppOptions* settings = GDALWarpAppOptionsNew(arguments, nullptr);
    CSLDestroy(arguments);
    if (!settings) { // the coordinate database is missing
        const QString reason = QString::fromUtf8(CPLGetLastErrorMsg());
        closeInputs();
        throw MapError(QStringLiteral("cannot start the conversion: %1").arg(reason));
    }
    GDALWarpAppOptionsSetProgress(settings, onWarpProgress, &progress);
    CPLErrorReset();
    int misused = FALSE;
    const GDALDatasetH output = GDALWarp(file.toUtf8().constData(), nullptr, static_cast<int>(inputs.size()),
                                         inputs.data(), settings, &misused);
    const QString reason = QString::fromUtf8(CPLGetLastErrorMsg());
    const bool failed = !output || CPLGetLastErrorType() >= CE_Failure;
    GDALWarpAppOptionsFree(settings);
    const bool written = !output || GDALClose(output) == CE_None;
    closeInputs();
    progress.work->check();
    if (failed || !written)
        throw MapError(QStringLiteral("cannot make %1: %2").arg(file.section(QLatin1Char('/'), -1), reason),
                       MapError::Kind::Network);
}

void makeElevation(Http& http, const MapPlan& plan, const QDir& folder, const Work& work)
{
    QStringList files;
    QStringList temporary;
    quint64 total = 0;
    for (const ElevationCell& cell : plan.sources->elevation)
        total += cell.copernicus ? 0 : cell.bytes;
    quint64 before = 0;
    double loaded = 0.0;
    for (const ElevationCell& cell : plan.sources->elevation) {
        if (cell.copernicus) {
            files.append(QStringLiteral("/vsicurl/") + cell.url.toString());
            continue;
        }
        const QString name = cell.url.fileName(); // GDAL knows the place of an SRTM file by its name
        http.download(cell.url, folder.filePath(name), cell.bytes, [&](quint64 done) {
            loaded = 0.7 * double(before + done) / double(total);
            work.report(BuildStep::Elevation, loaded);
        });
        before += cell.bytes;
        temporary.append(folder.filePath(name));
        files.append(QStringLiteral("/vsigzip/") + folder.filePath(name));
    }
    const QStringList options{QStringLiteral("-r"),  QStringLiteral("bilinear"),
                              QStringLiteral("-ot"), QStringLiteral("Float32"),
                              QStringLiteral("-co"), QStringLiteral("COMPRESS=DEFLATE"),
                              QStringLiteral("-co"), QStringLiteral("PREDICTOR=FLOATING_POINT"),
                              QStringLiteral("-tr")};
    const double middle = loaded + (1.0 - loaded) * 0.7;
    warp(files, folder.filePath(QStringLiteral("dem.tif")), plan.bounds,
         options + QStringList{QStringLiteral("0.000277777778"), QStringLiteral("0.000277777778")},
         {&work, BuildStep::Elevation, loaded, middle});
    warp(files, folder.filePath(QStringLiteral("dem_context.tif")), plan.region,
         options + QStringList{QStringLiteral("0.000833333333"), QStringLiteral("0.000833333333")},
         {&work, BuildStep::Elevation, middle, 1.0});
    for (const QString& file : std::as_const(temporary))
        QFile::remove(file);
}

void makeImagery(const MapPlan& plan, const QDir& folder, const Work& work)
{
    QStringList files;
    for (const Scene& scene : plan.sources->scenes)
        files.append(QStringLiteral("/vsicurl/") + scene.image.toString());
    const QStringList options{QStringLiteral("-r"),         QStringLiteral("cubic"),
                              QStringLiteral("-srcnodata"), QStringLiteral("0"),
                              QStringLiteral("-co"),        QStringLiteral("COMPRESS=JPEG"),
                              QStringLiteral("-co"),        QStringLiteral("QUALITY=88"),
                              QStringLiteral("-co"),        QStringLiteral("BLOCKSIZE=512"),
                              QStringLiteral("-tr")};
    constexpr double Context = 0.25;
    warp(files, folder.filePath(QStringLiteral("imagery_context.tif")), plan.region,
         options + QStringList{QStringLiteral("0.0006"), QStringLiteral("0.0006")},
         {&work, BuildStep::Imagery, 0.0, Context});
    warp(files, folder.filePath(QStringLiteral("imagery.tif")), plan.bounds,
         options + QStringList{QStringLiteral("0.0001"), QStringLiteral("0.0001")},
         {&work, BuildStep::Imagery, Context, 1.0});
}

/// The height of the ground, or 0 where it is unknown.
double groundAt(const QString& elevation, const GeoPoint& point)
{
    const GDALDatasetH data = GDALOpenEx(elevation.toUtf8().constData(), GDAL_OF_RASTER | GDAL_OF_READONLY,
                                         nullptr, nullptr, nullptr);
    if (!data)
        return 0.0;
    std::array<double, 6> grid{};
    float height = 0.0F;
    bool ok = GDALGetGeoTransform(data, grid.data()) == CE_None;
    const int column = ok ? static_cast<int>((point.longitudeDeg - grid[0]) / grid[1]) : 0;
    const int row = ok ? static_cast<int>((point.latitudeDeg - grid[3]) / grid[5]) : 0;
    ok = ok && GDALRasterIO(GDALGetRasterBand(data, 1), GF_Read, column, row, 1, 1, &height, 1, 1,
                            GDT_Float32, 0, 0) == CE_None;
    GDALClose(data);
    return ok && std::abs(height) < 9000.0F ? static_cast<double>(height) : 0.0;
}

#endif

QByteArray catalogOf(const MapPlan& plan, double groundM)
{
    const MapSources& sources = *plan.sources;
    const bool copernicus = sources.elevation.constFirst().copernicus;
    const QString datum = copernicus ? QStringLiteral("EGM2008") : QStringLiteral("EGM96");
    const QString elevationSource =
        copernicus
            ? QStringLiteral("© DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided "
                             "under COPERNICUS by the "
                             "European Union and ESA; all rights reserved")
            : QStringLiteral(
                  "Terrain Tiles (Mapzen, hosted on AWS): SRTM data courtesy of the U.S. Geological Survey");
    QStringList years;
    for (const Scene& scene : sources.scenes) {
        const QString year = QString::number(scene.date.year());
        if (!years.contains(year))
            years.append(year);
    }
    years.sort();
    const QString imagerySource =
        QStringLiteral("Contains modified Copernicus Sentinel data %1").arg(years.join(QStringLiteral(", ")));

    QJsonArray layers;
    const auto add = [&layers](const char* id, const char* kind, const char* path, const QString& attribution,
                               const QString& verticalDatum = {}) {
        QJsonObject layer{{QStringLiteral("id"), QLatin1String(id)},
                          {QStringLiteral("kind"), QLatin1String(kind)},
                          {QStringLiteral("path"), QLatin1String(path)},
                          {QStringLiteral("attribution"), attribution}};
        if (!verticalDatum.isEmpty())
            layer.insert(QStringLiteral("verticalDatum"), verticalDatum);
        layers.append(layer);
    };
    add("dem-context", "elevation", "dem_context.tif", elevationSource, datum);
    add("dem", "elevation", "dem.tif", elevationSource, datum);
    add("imagery-context", "imagery", "imagery_context.tif", imagerySource);
    add("imagery", "imagery", "imagery.tif", imagerySource);
    add("basemap", "vectorTiles", "basemap.mbtiles",
        QStringLiteral("© OpenStreetMap contributors, Protomaps"));
    if (plan.withBuildings)
        add("buildings", "buildings", "buildings.mbtiles", QStringLiteral("Microsoft Building Footprints"));

    QJsonObject names;
    for (auto it = plan.area.names.begin(); it != plan.area.names.end(); ++it)
        names.insert(it.key(), it.value());
    const GeoPoint& center = plan.area.center;
    // Flat roofs in the hot and dry south, pitched ones where it rains and snows.
    const double latitude = std::abs(center.latitudeDeg);
    const double pitchedRoofs = latitude < 37.0 ? 0.1 : latitude < 43.0 ? 0.3 : 0.75;
    return QJsonDocument(
               QJsonObject{
                   {QStringLiteral("version"), 1},
                   {QStringLiteral("name"), plan.area.names.value(QStringLiteral("en"), plan.area.name)},
                   {QStringLiteral("names"), names},
                   {QStringLiteral("bounds"),
                    QJsonArray{plan.bounds.west, plan.bounds.south, plan.bounds.east, plan.bounds.north}},
                   {QStringLiteral("home"),
                    QJsonObject{{QStringLiteral("lat"), center.latitudeDeg},
                                {QStringLiteral("lon"), center.longitudeDeg},
                                {QStringLiteral("alt"), std::round(groundM + StartHeightM)}}},
                   {QStringLiteral("city"), QJsonObject{{QStringLiteral("pitchedRoofs"), pitchedRoofs},
                                                        {QStringLiteral("inventHouses"), true}}},
                   {QStringLiteral("layers"), layers},
               })
        .toJson();
}

} // namespace

QString buildMap(const MapPlan& plan, MapStore& store, const BuildProgress& progress,
                 const std::atomic_bool& cancelled)
{
    if (!plan.sources)
        throw MapError(QStringLiteral("nothing planned"));
    if (store.freeBytes() >= 0 && static_cast<quint64>(store.freeBytes()) < plan.workBytes())
        throw MapError(QStringLiteral("not enough free disk space"), MapError::Kind::Disk);
#ifndef TG_HAVE_GDAL
    Q_UNUSED(progress)
    Q_UNUSED(cancelled)
    throw MapError(QStringLiteral("this build of the program has no GDAL"));
#else
    const QString id = store.newId(plan.area.names.value(QStringLiteral("en"), plan.area.name));
    const QDir folder(store.workFolder(id));
    if (!QDir().mkpath(folder.path()))
        throw MapError(QStringLiteral("cannot write to %1").arg(QDir::toNativeSeparators(store.root())),
                       MapError::Kind::Disk);
    auto lock = std::make_unique<QLockFile>(folder.filePath(QStringLiteral("work.lock")));
    lock->setStaleLockTime(0);
    lock->tryLock(0);
    try {
        GDALAllRegister();
        const RemoteReading reading;
        const Work work(plan, progress, cancelled);
        Http http(cancelled);
        work.report(BuildStep::Basemap, 0.0);
        const QString basemap = folder.filePath(QStringLiteral("basemap.mbtiles"));
        downloadBasemap(http, plan, basemap, work);
        makeElevation(http, plan, folder, work);
        makeImagery(plan, folder, work);
        if (plan.withBuildings) {
            QStringList files;
            quint64 before = 0;
            for (const MapSources::Footprints& part : plan.sources->buildings) {
                const QString file =
                    folder.filePath(QStringLiteral("footprints-%1.csv.gz").arg(files.size()));
                http.download(part.url, file, 0, [&](quint64 done) {
                    work.report(BuildStep::Buildings,
                                0.7 * double(before + done) / double(plan.buildingsBytes));
                });
                before += part.bytes;
                files.append(file);
            }
            work.report(BuildStep::Buildings, 0.75);
            mergeBuildings(basemap, files, plan.bounds, folder.filePath(QStringLiteral("buildings.mbtiles")),
                           [&work] { work.check(); });
            for (const QString& file : std::as_const(files))
                QFile::remove(file);
        }
        QSaveFile catalog(folder.filePath(QStringLiteral("catalog.json")));
        const QByteArray json =
            catalogOf(plan, groundAt(folder.filePath(QStringLiteral("dem.tif")), plan.area.center));
        if (!catalog.open(QIODevice::WriteOnly) || catalog.write(json) != json.size() || !catalog.commit())
            throw MapError(catalog.errorString(), MapError::Kind::Disk);
        work.check();
        lock.reset();
        if (!store.finish(id))
            throw MapError(QStringLiteral("cannot write to %1").arg(QDir::toNativeSeparators(store.root())),
                           MapError::Kind::Disk);
        return id;
    } catch (...) {
        lock.reset();
        QDir(folder).removeRecursively();
        throw;
    }
#endif
}

} // namespace TerraGlide
