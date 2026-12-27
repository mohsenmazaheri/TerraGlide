// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/city/CityTile.h"

#include "terraglide/geocore/Angles.h"
#include "terraglide/tiles/WebMercator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <QImage>
#include <QLineF>
#include <QPainter>

namespace TerraGlide {

namespace {

constexpr double FloorM = 3.1;
constexpr int MaskPixels = 1024;
constexpr qsizetype MostTrees = 3200;

double signedArea(const QPolygonF& ring)
{
    double twice = 0.0;
    for (qsizetype i = 0; i < ring.size(); ++i) {
        const QPointF& a = ring[i];
        const QPointF& b = ring[(i + 1) % ring.size()];
        twice += a.x() * b.y() - b.x() * a.y();
    }
    return twice / 2.0;
}

/// True metres on the ellipsoid of a mercator tile.
QSizeF tileSize(const TileId& id)
{
    const double count = std::exp2(id.zoom);
    const double latitude =
        degreesToRadians(WebMercator::fromWorld({(id.x + 0.5) / count, (id.y + 0.5) / count}).latitudeDeg);
    constexpr double A = 6378137.0;
    constexpr double E2 = 6.69437999014e-3;
    const double w = std::sqrt(1.0 - E2 * std::pow(std::sin(latitude), 2.0));
    const double mercator = 2.0 * std::numbers::pi * std::cos(latitude) / count; // radians of the sphere
    return {mercator * A / w, mercator * A * (1.0 - E2) / (w * w * w)};
}

/// Moves geometry from [0, 1] across the tile (y southwards) to metres from its middle (y northwards).
class ToMetres
{
public:
    explicit ToMetres(const QSizeF& size) : m_size(size) {}
    QPolygonF operator()(const QPolygonF& part) const
    {
        QPolygonF result;
        result.reserve(part.size());
        for (const QPointF& p : part) {
            const QPointF point((p.x() - 0.5) * m_size.width(), (0.5 - p.y()) * m_size.height());
            if (result.isEmpty() || result.last() != point)
                result.append(point);
        }
        return result;
    }

private:
    QSizeF m_size;
};

struct HeightHint
{
    double areaM2 = 0.0;
    QString detail;
    double tagged = 0.0;
};

double heightOf(const HeightHint& hint, const CityStyle& style, CityRandom& random)
{
    if (hint.tagged > 2.0)
        return std::min(hint.tagged, 500.0);
    const QString& kind = hint.detail;
    const auto floors = [&random](int low, int high) { return random.integer(low, high) * FloorM + 0.5; };
    if (hint.areaM2 < 35.0 || kind.startsWith(QLatin1String("garage")) || kind == QLatin1String("shed") ||
        kind == QLatin1String("roof") || kind == QLatin1String("kiosk"))
        return random.real(2.6, 3.4);
    if (kind == QLatin1String("house") || kind == QLatin1String("detached") ||
        kind == QLatin1String("residential_house"))
        return floors(1, std::max(2, style.lowFloorsMax));
    if (kind == QLatin1String("industrial") || kind == QLatin1String("warehouse") ||
        kind == QLatin1String("retail"))
        return random.real(6.0, 10.0);
    if (kind == QLatin1String("apartments"))
        return floors(style.highFloorsMin, style.highFloorsMax);
    if (hint.areaM2 < 260.0)
        return floors(style.lowFloorsMin, style.lowFloorsMax);
    if (hint.areaM2 < 3500.0)
        return floors(style.highFloorsMin, style.highFloorsMax);
    return random.real(7.0, 14.0); // halls, stations, shopping centres
}

/// `parts`: reads the parts of landmarks with their exact heights instead of whole buildings.
QList<CityBuilding> readBuildings(const CityTile& tile, const TileLayer& layer, const CityStyle& style,
                                  const ToMetres& toMetres, bool parts)
{
    QList<CityBuilding> result;
    const QRectF own(-tile.sizeM.width() / 2.0, -tile.sizeM.height() / 2.0, tile.sizeM.width(),
                     tile.sizeM.height());
    for (const TileFeature& feature : layer.features) {
        if (feature.type != GeometryType::Polygon ||
            (feature.tag("kind") == QLatin1String("building_part")) != parts)
            continue;
        const double top = feature.tags.value(QStringLiteral("height")).toDouble();
        const double bottom = feature.tags.value(QStringLiteral("min_height")).toDouble();
        if (parts && top <= std::max(bottom, 0.0))
            continue;
        std::optional<CityBuilding> current;
        const auto finish = [&] {
            if (!current)
                return;
            // The same building is also in the neighbour tile when it stands near the edge.
            const QPointF middle = current->box.center();
            if (middle.x() < own.left() || middle.x() >= own.right() || middle.y() < own.top() ||
                middle.y() >= own.bottom())
                return;
            const HeightHint hint{signedArea(current->outline), feature.tag("kind_detail"), top};
            current->seed = static_cast<std::uint32_t>(
                qHashMulti(17, tile.id.x, tile.id.y, qRound(middle.x() * 4.0), qRound(middle.y() * 4.0)));
            CityRandom random(current->seed);
            current->heightM = parts ? std::min(top, 900.0) : heightOf(hint, style, random);
            current->fromM = parts ? std::max(bottom, 0.0) : 0.0;
            result.append(*current);
        };
        for (const QPolygonF& part : feature.parts) {
            QPolygonF ring = toMetres(part);
            if (ring.size() > 1 && ring.first() == ring.last())
                ring.removeLast();
            const double area = signedArea(ring);
            if (ring.size() < 3 || std::abs(area) < 6.0)
                continue;
            if (area <
                0.0) { // clockwise on screen was the outside; here y grows upwards, so it turned around
                std::reverse(ring.begin(), ring.end());
                finish();
                current = CityBuilding();
                current->outline = ring;
                current->box = ring.boundingRect();
            } else if (current) {
                std::reverse(ring.begin(), ring.end());
                current->holes.append(ring);
            }
        }
        finish();
    }
    return result;
}

/// Puts the parts of landmarks in the place of the plain blocks that stand for them.
void addParts(CityTile& tile, QList<CityBuilding> parts)
{
    constexpr double SamePlaceM = 4.0;
    constexpr double VeryTallM = 150.0;
    constexpr double WidestShaftM = 35.0;
    for (qsizetype i = 0; i < parts.size(); ++i) {
        double top = 0.0;
        for (qsizetype j = parts.size(); j-- > 0;) {
            if (QLineF(parts[i].box.center(), parts[j].box.center()).length() > SamePlaceM)
                continue;
            parts[i].seed = parts[j].seed; // one colour from the bottom to the top
            top = std::max(top, parts[j].heightM);
        }
        parts[i].bareShaft = top > VeryTallM && parts[i].box.width() < WidestShaftM;
    }
    const auto isReplaced = [&parts](const CityBuilding& building) {
        const double area = signedArea(building.outline);
        return std::any_of(parts.begin(), parts.end(), [&](const CityBuilding& part) {
            return building.outline.containsPoint(part.box.center(), Qt::OddEvenFill) &&
                   signedArea(part.outline) > area * 0.5;
        });
    };
    tile.buildings.removeIf(isReplaced);
    tile.buildings.append(parts);
}

std::optional<CityArea::Kind> areaKind(const QString& kind)
{
    static const QHash<QString, CityArea::Kind> kinds = [] {
        QHash<QString, CityArea::Kind> result;
        for (const char* name : {"park", "grass", "garden", "grassland", "meadow", "playground", "cemetery",
                                 "golf_course", "scrub", "recreation_ground", "village_green"})
            result.insert(QLatin1String(name), CityArea::Kind::Grass);
        for (const char* name : {"wood", "forest", "orchard"})
            result.insert(QLatin1String(name), CityArea::Kind::Wood);
        result.insert(QStringLiteral("pitch"), CityArea::Kind::Field);
        result.insert(QStringLiteral("stadium"), CityArea::Kind::Field);
        for (const char* name : {"pedestrian", "platform", "parking", "runway", "taxiway"})
            result.insert(QLatin1String(name), CityArea::Kind::Paved);
        return result;
    }();
    const auto found = kinds.constFind(kind);
    return found == kinds.constEnd() ? std::nullopt : std::optional(*found);
}

void readAreas(CityTile& tile, const VectorTile& basemap, const ToMetres& toMetres)
{
    const auto add = [&](const TileFeature& feature, CityArea::Kind kind) {
        CityArea area;
        area.kind = kind;
        area.path.setFillRule(Qt::OddEvenFill);
        for (const QPolygonF& part : feature.parts)
            area.path.addPolygon(toMetres(part));
        area.box = area.path.boundingRect();
        tile.areas.append(area);
    };
    if (const TileLayer* layer = basemap.layer(QStringLiteral("landuse"))) {
        for (const TileFeature& feature : layer->features) {
            if (const auto kind = areaKind(feature.tag("kind"));
                kind && feature.type == GeometryType::Polygon)
                add(feature, *kind);
        }
        std::stable_sort(tile.areas.begin(), tile.areas.end(),
                         [](const CityArea& a, const CityArea& b) { return a.kind < b.kind; });
    }
    if (const TileLayer* layer = basemap.layer(QStringLiteral("water"))) {
        for (const TileFeature& feature : layer->features) {
            const QString kind = feature.tag("kind");
            const bool pool = kind == QLatin1String("swimming_pool") || kind == QLatin1String("fountain");
            if (feature.type == GeometryType::Polygon)
                add(feature, pool ? CityArea::Kind::Pool : CityArea::Kind::Water);
        }
    }
}

struct RoadShape
{
    CityRoad::Kind kind;
    double widthM;
};

std::optional<RoadShape> roadShape(const TileFeature& road)
{
    using Kind = CityRoad::Kind;
    const QString kind = road.tag("kind");
    const QString detail = road.tag("kind_detail");
    if (road.tags.value(QStringLiteral("is_tunnel")).toBool() || detail == QLatin1String("subway"))
        return std::nullopt;
    if (kind == QLatin1String("rail"))
        return RoadShape{Kind::Rail, 3.2};
    if (kind == QLatin1String("aeroway"))
        return RoadShape{Kind::Main, detail == QLatin1String("runway") ? 45.0 : 18.0};
    if (detail == QLatin1String("track"))
        return RoadShape{Kind::Track, 2.8};
    if (kind == QLatin1String("path"))
        return RoadShape{Kind::Footway, detail == QLatin1String("pedestrian") ? 7.0 : 2.2};
    const bool link = detail.endsWith(QLatin1String("_link"));
    if (kind == QLatin1String("highway") || detail.startsWith(QLatin1String("trunk")))
        return RoadShape{Kind::Motorway, link ? 7.0 : 13.5}; // each direction is a line of its own
    if (detail.startsWith(QLatin1String("primary")))
        return RoadShape{Kind::Main, link ? 6.5 : 13.0};
    if (detail.startsWith(QLatin1String("secondary")))
        return RoadShape{Kind::Main, link ? 6.0 : 11.5};
    if (detail.startsWith(QLatin1String("tertiary")))
        return RoadShape{Kind::Main, link ? 6.0 : 9.5};
    if (detail == QLatin1String("service") || detail == QLatin1String("living_street"))
        return RoadShape{Kind::Service, 4.4};
    if (kind == QLatin1String("minor_road") || kind == QLatin1String("other") ||
        kind == QLatin1String("major_road"))
        return RoadShape{Kind::Street, 7.0};
    return std::nullopt;
}

void readRoads(CityTile& tile, const VectorTile& basemap, const ToMetres& toMetres)
{
    const auto add = [&](const TileFeature& feature, const RoadShape& shape) {
        CityRoad road;
        road.kind = shape.kind;
        road.widthM = shape.widthM;
        for (const QPolygonF& part : feature.parts) {
            const QPolygonF line = toMetres(part);
            if (line.size() < 2)
                continue;
            road.path.moveTo(line.first());
            for (qsizetype i = 1; i < line.size(); ++i)
                road.path.lineTo(line[i]);
            road.lines.append(line);
        }
        const double margin = shape.widthM / 2.0 + 3.0;
        road.box = road.path.boundingRect().adjusted(-margin, -margin, margin, margin);
        if (!road.lines.isEmpty())
            tile.roads.append(road);
    };
    if (const TileLayer* layer = basemap.layer(QStringLiteral("roads"))) {
        for (const TileFeature& feature : layer->features) {
            if (const auto shape = roadShape(feature); shape && feature.type == GeometryType::Line)
                add(feature, *shape);
        }
    }
    if (const TileLayer* layer = basemap.layer(QStringLiteral("water"))) {
        for (const TileFeature& feature : layer->features) {
            if (feature.type == GeometryType::Line &&
                !feature.tags.value(QStringLiteral("is_tunnel")).toBool())
                add(feature,
                    {CityRoad::Kind::Stream, feature.tag("kind") == QLatin1String("river") ? 12.0 : 3.0});
        }
    }
    std::stable_sort(tile.roads.begin(), tile.roads.end(),
                     [](const CityRoad& a, const CityRoad& b) { return a.kind < b.kind; });
}

/// Where no tree can stand: on buildings, on streets and in water.
QImage occupiedGround(const CityTile& tile, const QTransform& toMask)
{
    QImage mask(MaskPixels, MaskPixels, QImage::Format_Grayscale8);
    mask.fill(0);
    QPainter painter(&mask);
    painter.setTransform(toMask);
    painter.setBrush(Qt::white);
    painter.setPen(QPen(Qt::white, 3.0));
    for (const CityBuilding& building : tile.buildings)
        painter.drawPolygon(building.outline);
    for (const CityArea& area : tile.areas) {
        if (area.kind == CityArea::Kind::Water || area.kind == CityArea::Kind::Pool ||
            area.kind == CityArea::Kind::Field)
            painter.drawPath(area.path);
    }
    painter.setBrush(Qt::NoBrush);
    for (const CityRoad& road : tile.roads) {
        painter.setPen(QPen(Qt::white, road.widthM + 2.0, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
        painter.drawPath(road.path);
    }
    return mask;
}

/// Many cities have streets but hardly any houses on the free maps. Where a neighbourhood with streets has
/// none, rows of plain houses go along them.
void inventHouses(CityTile& tile, const CityStyle& style)
{
    constexpr int Cells = 7;            // per side: blocks of about 130 m
    constexpr double BuiltShare = 0.05; // mapped well enough from here on
    constexpr double StreetsM = 110.0;  // less is a road through open land
    constexpr double StepM = 10.0;
    const double width = tile.sizeM.width();
    const double height = tile.sizeM.height();
    const auto cellOf = [&](const QPointF& at) {
        const int column = std::clamp(static_cast<int>((at.x() / width + 0.5) * Cells), 0, Cells - 1);
        const int row = std::clamp(static_cast<int>((at.y() / height + 0.5) * Cells), 0, Cells - 1);
        return static_cast<size_t>(row * Cells + column);
    };
    const QRectF own(-width / 2.0, -height / 2.0, width, height);
    std::array<double, static_cast<size_t>(Cells * Cells)> built{};
    std::array<double, static_cast<size_t>(Cells * Cells)> streets{};
    for (const CityBuilding& building : tile.buildings)
        built[cellOf(building.box.center())] += signedArea(building.outline);
    const auto hasHouses = [](const CityRoad& road) {
        return road.kind == CityRoad::Kind::Street || road.kind == CityRoad::Kind::Service;
    };
    for (const CityRoad& road : tile.roads) {
        if (!hasHouses(road))
            continue;
        for (const QPolygonF& line : road.lines) {
            for (qsizetype i = 1; i < line.size(); ++i) {
                const QLineF piece(line[i - 1], line[i]);
                const int steps = std::max(1, static_cast<int>(piece.length() / StepM));
                for (int step = 0; step < steps; ++step) {
                    const QPointF at = piece.pointAt((step + 0.5) / steps);
                    if (own.contains(at))
                        streets[cellOf(at)] += piece.length() / steps;
                }
            }
        }
    }
    const double cellM2 = width * height / (Cells * Cells);
    const auto isEmpty = [&](const QPointF& at) {
        const size_t cell = cellOf(at);
        return built[cell] < cellM2 * BuiltShare && streets[cell] > StreetsM;
    };

    const QTransform toMask(MaskPixels / width, 0, 0, -MaskPixels / height, MaskPixels / 2.0,
                            MaskPixels / 2.0);
    QImage occupied = occupiedGround(tile, toMask);
    QPainter painter(&occupied);
    painter.setTransform(toMask);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::white);
    for (const CityArea& area : tile.areas)
        painter.drawPath(area.path); // no houses in parks either
    const auto isFree = [&](const QPolygonF& outline) {
        constexpr int Checks = 4;
        for (int i = 0; i <= Checks; ++i) {
            for (int j = 0; j <= Checks; ++j) {
                const QPointF at = outline[0] + (outline[1] - outline[0]) * i / Checks +
                                   (outline[3] - outline[0]) * j / Checks;
                const QPoint pixel = toMask.map(at).toPoint();
                if (!occupied.rect().contains(pixel) || occupied.constScanLine(pixel.y())[pixel.x()] > 60)
                    return false;
            }
        }
        return true;
    };

    CityRandom random(static_cast<std::uint32_t>(qHashMulti(11, tile.id.x, tile.id.y)));
    for (const CityRoad& road : std::as_const(tile.roads)) {
        if (!hasHouses(road))
            continue;
        for (const QPolygonF& line : road.lines) {
            for (qsizetype i = 1; i < line.size(); ++i) {
                const QLineF piece(line[i - 1], line[i]);
                const double length = piece.length();
                if (length < 8.0)
                    continue;
                const QPointF along(piece.dx() / length, piece.dy() / length);
                for (const double direction : {-1.0, 1.0}) {
                    const QPointF away(-along.y() * direction, along.x() * direction);
                    for (double walked = random.real(0.0, 3.0); walked < length;) {
                        const double front = random.real(8.0, 15.0);
                        const double depth = random.real(9.0, 15.0);
                        const QPointF corner =
                            piece.p1() + along * walked + away * (road.widthM / 2.0 + random.real(2.2, 3.4));
                        walked += front + (random.real() < 0.15 ? random.real(3.0, 9.0) : 0.4);
                        if (walked > length + front / 2.0 || random.real() < 0.06 || !isEmpty(corner))
                            continue;
                        QPolygonF outline{corner, corner + along * front,
                                          corner + along * front + away * depth, corner + away * depth};
                        if (!isFree(outline))
                            continue;
                        painter.drawPolygon(outline);
                        if (signedArea(outline) < 0.0)
                            std::reverse(outline.begin(), outline.end());
                        CityBuilding house;
                        house.outline = outline;
                        house.box = outline.boundingRect();
                        house.seed = random.next();
                        house.heightM = heightOf({front * depth, {}, 0.0}, style, random);
                        tile.buildings.append(house);
                    }
                }
            }
        }
    }
}

void plantTrees(CityTile& tile)
{
    const double width = tile.sizeM.width();
    const double height = tile.sizeM.height();
    const QTransform toMask(MaskPixels / width, 0, 0, -MaskPixels / height, MaskPixels / 2.0,
                            MaskPixels / 2.0);
    const QImage occupied = occupiedGround(tile, toMask);
    CityRandom random(static_cast<std::uint32_t>(qHashMulti(5, tile.id.x, tile.id.y)));

    const auto plant = [&](const QPointF& at, double low, double high) {
        const QPoint pixel = toMask.map(at).toPoint();
        if (!occupied.rect().contains(pixel) || occupied.constScanLine(pixel.y())[pixel.x()] > 60)
            return;
        tile.trees.append({at, random.real(low, high), random.next()});
    };

    for (const CityRoad& road : tile.roads) { // avenues first
        const bool avenue = road.kind == CityRoad::Kind::Main && road.widthM < 15.0;
        if (!avenue && road.kind != CityRoad::Kind::Street)
            continue;
        const double share = avenue ? 0.75 : 0.22;
        const double aside = road.widthM / 2.0 + 2.4;
        for (const QPolygonF& line : road.lines) {
            double next = random.real(2.0, 11.0);
            double walked = 0.0;
            for (qsizetype i = 1; i < line.size(); ++i) {
                const QLineF piece(line[i - 1], line[i]);
                const double length = piece.length();
                if (length < 0.01)
                    continue;
                const QPointF side(piece.dy() / length * aside, -piece.dx() / length * aside);
                for (; next < walked + length; next += random.real(9.0, 13.0)) {
                    const QPointF at = piece.pointAt((next - walked) / length);
                    for (const double direction : {-1.0, 1.0}) {
                        if (random.real() < share)
                            plant(at + side * direction, 5.0, 10.5);
                    }
                }
                walked += length;
            }
        }
    }

    for (const CityArea& area : tile.areas) {
        if (area.kind != CityArea::Kind::Grass && area.kind != CityArea::Kind::Wood)
            continue;
        const double spacing = area.kind == CityArea::Kind::Wood ? 9.0 : 13.5;
        const QRectF box = area.box.intersected(QRectF(-width / 2.0, -height / 2.0, width, height));
        for (double y = std::floor(box.top() / spacing) * spacing; y < box.bottom(); y += spacing) {
            for (double x = std::floor(box.left() / spacing) * spacing; x < box.right(); x += spacing) {
                const QPointF at(x + random.real(0.0, spacing), y + random.real(0.0, spacing));
                if (area.path.contains(at))
                    plant(at, 5.0, 12.0);
            }
        }
    }
    if (tile.trees.size() > MostTrees) { // a whole forest: thin it out evenly
        QList<CityTree> kept;
        kept.reserve(MostTrees);
        const double step = static_cast<double>(tile.trees.size()) / static_cast<double>(MostTrees);
        for (qsizetype i = 0; i < MostTrees; ++i)
            kept.append(tile.trees[static_cast<qsizetype>(static_cast<double>(i) * step)]);
        tile.trees = kept;
    }
}

} // namespace

std::uint32_t CityRandom::next() // splitmix64
{
    m_state += 0x9E3779B97F4A7C15ULL;
    std::uint64_t z = m_state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return static_cast<std::uint32_t>((z ^ (z >> 31)) >> 32);
}

double CityRandom::real(double low, double high)
{
    return low + (high - low) * (next() / 4294967296.0);
}

int CityRandom::integer(int low, int high)
{
    return low + static_cast<int>(real() * (high - low + 1));
}

CityTile CityTile::build(const TileId& id, const VectorTile& basemap, const VectorTile* buildings,
                         const CityStyle& style)
{
    CityTile tile;
    tile.id = id;
    tile.sizeM = tileSize(id);
    const ToMetres toMetres(tile.sizeM);
    const QString name = QStringLiteral("buildings");
    if (const TileLayer* layer = buildings ? buildings->layer(name) : basemap.layer(name))
        tile.buildings = readBuildings(tile, *layer, style, toMetres, false);
    if (const TileLayer* layer = basemap.layer(name))
        addParts(tile, readBuildings(tile, *layer, style, toMetres, true));
    readAreas(tile, basemap, toMetres);
    readRoads(tile, basemap, toMetres);
    if (style.inventHouses)
        inventHouses(tile, style);
    plantTrees(tile);
    return tile;
}

const CityBuilding* CityTile::buildingAt(const QPointF& point) const
{
    const CityBuilding* tallest = nullptr;
    for (const CityBuilding& building : buildings) {
        if (building.box.contains(point) && (!tallest || building.heightM > tallest->heightM) &&
            building.outline.containsPoint(point, Qt::OddEvenFill))
            tallest = &building;
    }
    return tallest;
}

} // namespace TerraGlide
