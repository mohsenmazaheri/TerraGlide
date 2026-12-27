// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "BuildingMerge.h"

#include "Http.h"
#include "MbtilesWriter.h"
#include "terraglide/tiles/MbtilesReader.h"
#include "terraglide/tiles/VectorTile.h"
#include "terraglide/tiles/WebMercator.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <memory>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QPolygonF>
#include <vector>
#include <zlib.h>

namespace TerraGlide {

namespace {

constexpr int Zoom = 15;
constexpr int Extent = 4096;
constexpr double SmallestM2 = 14.0;
constexpr int CellsPerTile = 32; // about 30 m: the search grid for overlaps
constexpr int LinesPerTick = 2000;

using Ring = QPolygonF; // not closed, coordinates across the tile

double area(const Ring& ring)
{
    double sum = 0.0;
    for (qsizetype i = 0; i < ring.size(); ++i) {
        const QPointF& a = ring[i];
        const QPointF& b = ring[(i + 1) % ring.size()];
        sum += a.x() * b.y() - b.x() * a.y();
    }
    return sum / 2.0;
}

QPointF middle(const Ring& ring)
{
    return ring.boundingRect().center();
}

/// The buildings of one tile and a grid that finds those around a point.
class Tile
{
public:
    void add(const QList<Ring>& rings, double height)
    {
        const int index = static_cast<int>(m_buildings.size());
        m_buildings.push_back({rings, height});
        eachCell(rings[0].boundingRect(), [&](std::pair<int, int> cell) {
            m_grid[cell].push_back(index);
            return false;
        });
    }

    /// Whether an earlier building already stands where `ring` would go.
    [[nodiscard]] bool covers(const Ring& ring) const
    {
        constexpr qsizetype Corners = 8;
        QList<QPointF> points = ring.mid(0, Corners);
        points.prepend(middle(ring));
        for (const QPointF& point : std::as_const(points)) {
            const auto near = m_grid.find({cell(point.x()), cell(point.y())});
            if (near == m_grid.end())
                continue;
            for (const int index : near->second) {
                if (outer(index).containsPoint(point, Qt::OddEvenFill))
                    return true;
            }
        }
        return eachCell(ring.boundingRect(), [&](std::pair<int, int> cell) {
            const auto near = m_grid.find(cell);
            return near != m_grid.end() &&
                   std::any_of(near->second.begin(), near->second.end(), [&](int index) {
                       return ring.containsPoint(middle(outer(index)), Qt::OddEvenFill);
                   });
        });
    }

    struct Building
    {
        QList<Ring> rings;
        double height = 0.0; ///< 0: unknown
    };
    [[nodiscard]] const std::vector<Building>& buildings() const { return m_buildings; }

private:
    static int cell(double position) { return static_cast<int>(std::floor(position * CellsPerTile)); }
    template <typename Check> static bool eachCell(const QRectF& box, const Check& check)
    {
        for (int column = cell(box.left()); column <= cell(box.right()); ++column) {
            for (int row = cell(box.top()); row <= cell(box.bottom()); ++row) {
                if (check(std::pair(column, row)))
                    return true;
            }
        }
        return false;
    }
    [[nodiscard]] const Ring& outer(int index) const
    {
        return m_buildings[static_cast<size_t>(index)].rings.constFirst();
    }

    std::vector<Building> m_buildings;
    std::map<std::pair<int, int>, std::vector<int>> m_grid;
};

QByteArray put(quint64 value)
{
    QByteArray out;
    for (; value > 0x7FU; value >>= 7U)
        out += static_cast<char>((value & 0x7FU) | 0x80U);
    out += static_cast<char>(value);
    return out;
}

QByteArray message(quint64 field, const QByteArray& data)
{
    return put(field << 3U | 2U) + put(static_cast<quint64>(data.size())) + data;
}

quint64 zigzag(int value)
{
    return value >= 0 ? static_cast<quint64>(value) << 1U
                      : (static_cast<quint64>(-static_cast<qint64>(value)) << 1U) - 1U;
}

/// A vector tile with one layer "buildings" and the optional attribute "height".
QByteArray encode(const std::vector<Tile::Building>& buildings)
{
    const auto decimetres = [](double height) { return std::lround(height * 10.0); };
    QMap<long, quint64> heights;
    for (const Tile::Building& building : buildings) {
        if (building.height > 0.0)
            heights.insert(decimetres(building.height), 0);
    }
    QByteArray layer = put(15U << 3U) + put(2) + message(1, "buildings") + message(3, "height") +
                       put(5U << 3U) + put(Extent);
    quint64 next = 0;
    for (auto it = heights.begin(); it != heights.end(); ++it) {
        it.value() = next++;
        const auto bits = std::bit_cast<quint64>(static_cast<double>(it.key()) / 10.0);
        QByteArray value = put(3U << 3U | 1U);
        for (unsigned byte = 0; byte < 8; ++byte)
            value += static_cast<char>(bits >> (8U * byte) & 0xFFU);
        layer += message(4, value);
    }
    for (const Tile::Building& building : buildings) {
        QByteArray geometry;
        QPoint at;
        for (qsizetype i = 0; i < building.rings.size(); ++i) {
            QPolygon points;
            for (const QPointF& corner : building.rings[i]) {
                const QPoint point = (corner * Extent).toPoint();
                if (points.isEmpty() || points.constLast() != point)
                    points.append(point);
            }
            if (points.size() > 1 && points.constFirst() == points.constLast())
                points.removeLast();
            if (points.size() < 3) {
                if (i == 0)
                    break;
                continue;
            }
            if ((area(Ring(points)) > 0.0) !=
                (i == 0)) // outer rings clockwise on screen, holes the other way
                std::reverse(points.begin(), points.end());
            for (qsizetype j = 0; j < points.size(); ++j) {
                if (j == 0)
                    geometry += put(1U << 3U | 1U);
                else if (j == 1)
                    geometry += put(static_cast<quint64>(points.size() - 1) << 3U | 2U);
                geometry += put(zigzag(points[j].x() - at.x())) + put(zigzag(points[j].y() - at.y()));
                at = points[j];
            }
            geometry += put(1U << 3U | 7U);
        }
        if (geometry.isEmpty())
            continue;
        QByteArray feature;
        if (building.height > 0.0)
            feature += message(2, put(0) + put(heights.value(decimetres(building.height))));
        layer += message(2, feature + put(3U << 3U) + put(3) + message(4, geometry));
    }
    return message(3, layer);
}

/// Calls `line` for every line of a gzip file.
void readLines(const QString& file, const std::function<void(const QByteArray&)>& line)
{
#ifdef Q_OS_WIN
    const std::unique_ptr<gzFile_s, int (*)(gzFile)> input(
        gzopen_w(reinterpret_cast<const wchar_t*>(file.utf16()), "rb"), gzclose);
#else
    const std::unique_ptr<gzFile_s, int (*)(gzFile)> input(gzopen(QFile::encodeName(file).constData(), "rb"),
                                                           gzclose);
#endif
    if (!input)
        throw MapError(QStringLiteral("cannot read %1").arg(file));
    constexpr unsigned ChunkSize = 1U << 20U;
    QByteArray chunk(ChunkSize, Qt::Uninitialized);
    QByteArray rest;
    while (const int count = gzread(input.get(), chunk.data(), ChunkSize)) {
        if (count < 0)
            throw MapError(QStringLiteral("damaged building data"));
        rest.append(chunk.constData(), count);
        qsizetype start = 0;
        for (qsizetype end = rest.indexOf('\n'); end >= 0; end = rest.indexOf('\n', start)) {
            line(rest.mid(start, end - start));
            start = end + 1;
        }
        rest.remove(0, start);
    }
    if (!rest.trimmed().isEmpty())
        line(rest);
}

} // namespace

MergedBuildings mergeBuildings(const QString& basemap, const QStringList& footprints, const GeoBounds& bounds,
                               const QString& output, const std::function<void()>& tick)
{
    constexpr int TilesPerSide = 1 << Zoom;
    std::map<std::pair<int, int>, Tile> tiles;
    MergedBuildings result;

    MbtilesReader reader;
    if (!reader.open(basemap))
        throw MapError(reader.error());
    reader.forEachTile(Zoom, [&](int x, int y, const QByteArray& data) {
        const auto decoded = VectorTile::decode(MbtilesReader::gunzip(data), {QStringLiteral("buildings")});
        const TileLayer* layer = decoded ? decoded->layer(QStringLiteral("buildings")) : nullptr;
        if (!layer)
            return;
        for (const TileFeature& feature : layer->features) {
            // The program reads building parts from the basemap itself.
            if (feature.type != GeometryType::Polygon || feature.parts.isEmpty() ||
                feature.tag("kind") == QLatin1String("building_part"))
                continue;
            QList<Ring> rings = feature.parts;
            for (Ring& ring : rings) {
                if (ring.size() > 1 && ring.isClosed())
                    ring.removeLast();
            }
            const QPointF at = middle(rings[0]);
            if (at.x() < 0.0 || at.x() >= 1.0 || at.y() < 0.0 ||
                at.y() >= 1.0) // the neighbours repeat buildings on the edge
                continue;
            tiles[{x, y}].add(rings, feature.tags.value(QStringLiteral("height")).toDouble());
            ++result.fromOpenStreetMap;
        }
        tick();
    });

    const double tileM = WebMercator::metresPerWorldUnit(bounds.center().latitudeDeg) / TilesPerSide;
    int lines = 0;
    for (const QString& file : footprints) {
        readLines(file, [&](const QByteArray& line) {
            if (++lines % LinesPerTick == 0)
                tick();
            const QJsonDocument feature = QJsonDocument::fromJson(line);
            const QJsonObject geometry = feature[QLatin1String("geometry")].toObject();
            const QJsonArray coordinates = geometry.value(QLatin1String("coordinates")).toArray();
            const QJsonArray first = coordinates.at(0).toArray().at(0).toArray();
            if (geometry.value(QLatin1String("type")).toString() != QLatin1String("Polygon") ||
                !bounds.contains({first.at(1).toDouble(), first.at(0).toDouble(), 0.0}))
                return;
            QList<Ring> rings;
            for (const QJsonValue& corners : coordinates) {
                Ring ring;
                const QJsonArray points = corners.toArray();
                for (qsizetype i = 0; i + 1 < points.size(); ++i) // the last one repeats the first
                    ring.append(WebMercator::toWorld(points[i].toArray().at(1).toDouble(),
                                                     points[i].toArray().at(0).toDouble()) *
                                TilesPerSide);
                rings.append(ring);
            }
            if (rings[0].size() < 3)
                return;
            const QPointF at = middle(rings[0]);
            const QPoint tile(static_cast<int>(std::floor(at.x())), static_cast<int>(std::floor(at.y())));
            for (Ring& ring : rings)
                ring.translate(-tile);
            if (std::abs(area(rings[0])) * tileM * tileM < SmallestM2)
                return;
            Tile& target = tiles[{tile.x(), tile.y()}];
            if (target.covers(rings[0]))
                return;
            target.add(
                rings,
                std::max(0.0, feature[QLatin1String("properties")][QLatin1String("height")].toDouble()));
            ++result.added;
        });
    }

    const QString zoom = QString::number(Zoom);
    MbtilesWriter writer(
        output,
        {{QStringLiteral("name"), QStringLiteral("Buildings")},
         {QStringLiteral("format"), QStringLiteral("pbf")},
         {QStringLiteral("type"), QStringLiteral("overlay")},
         {QStringLiteral("minzoom"), zoom},
         {QStringLiteral("maxzoom"), zoom},
         {QStringLiteral("bounds"), QStringLiteral("%1,%2,%3,%4")
                                        .arg(bounds.west)
                                        .arg(bounds.south)
                                        .arg(bounds.east)
                                        .arg(bounds.north)},
         {QStringLiteral("attribution"),
          QStringLiteral("© OpenStreetMap contributors, Microsoft Building Footprints (ODbL)")},
         {QStringLiteral("json"),
          QStringLiteral(R"({"vector_layers": [{"id": "buildings", "fields": {"height": "Number"}}]})")}});
    for (const auto& [at, tile] : tiles) {
        if (tile.buildings().empty())
            continue;
        writer.add({Zoom, at.first, at.second}, gzip(encode(tile.buildings())));
        tick();
    }
    writer.finish();
    return result;
}

} // namespace TerraGlide
