// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "TilePainter.h"

#include "terraglide/tiles/VectorTile.h"

#include <QPainter>
#include <QPainterPath>

#include <cmath>

namespace TerraGlide {

namespace {

constexpr double S = TilePainter::ImagePixels;

const QColor Background(0xF2, 0xEF, 0xE9);
const QColor Water(0xA6, 0xCB, 0xE3);
const QColor Green(0xCF, 0xE3, 0xBE);
const QColor Forest(0xBC, 0xD8, 0xAC);
const QColor Farm(0xEC, 0xEB, 0xD0);
const QColor BuiltUp(0xE9, 0xE4, 0xDC);
const QColor Special(0xE3, 0xDD, 0xE6);
const QColor Building(0xD9, 0xCF, 0xC4);
const QColor Boundary(0x9A, 0x7F, 0xA8);

struct RoadStyle
{
    int order;
    double widthAt15; ///< pixels in a 512 px tile at zoom 15
    QColor fill;
    QColor casing;
    int fromZoom;
};

const RoadStyle Motorway{5, 13.0, QColor(0xF2, 0x9B, 0x5C), QColor(0xC9, 0x6F, 0x35), 5};
const RoadStyle Trunk{4, 11.0, QColor(0xF7, 0xB9, 0x77), QColor(0xD0, 0x8E, 0x4A), 7};
const RoadStyle Primary{3, 9.0, QColor(0xFB, 0xD8, 0x94), QColor(0xCF, 0xA8, 0x5C), 9};
const RoadStyle Secondary{2, 7.5, QColor(0xFF, 0xF0, 0xB8), QColor(0xCF, 0xBE, 0x86), 10};
const RoadStyle Tertiary{1, 6.0, QColor(Qt::white), QColor(0xC9, 0xC2, 0xB8), 12};
const RoadStyle Minor{0, 4.0, QColor(Qt::white), QColor(0xD6, 0xD0, 0xC7), 13};
const RoadStyle Path{-1, 1.4, QColor(0xC4, 0xAE, 0x94), QColor(), 14};
const RoadStyle Rail{-2, 1.8, QColor(0x9C, 0x98, 0x96), QColor(), 11};

const RoadStyle* styleOf(const TileFeature& road)
{
    const QString kind = road.tag("kind");
    const QString detail = road.tag("kind_detail");
    if (kind == QLatin1String("highway"))
        return &Motorway;
    if (kind == QLatin1String("rail"))
        return &Rail;
    if (kind == QLatin1String("path"))
        return &Path;
    if (detail.startsWith(QLatin1String("trunk")))
        return &Trunk;
    if (detail.startsWith(QLatin1String("primary")))
        return &Primary;
    if (detail.startsWith(QLatin1String("secondary")))
        return &Secondary;
    if (detail.startsWith(QLatin1String("tertiary")))
        return &Tertiary;
    if (kind == QLatin1String("minor_road") || kind == QLatin1String("major_road") || kind == QLatin1String("other"))
        return &Minor;
    return nullptr;
}

QColor landuseColor(const QString& kind)
{
    if (kind == QLatin1String("wood") || kind == QLatin1String("forest") || kind == QLatin1String("nature_reserve"))
        return Forest;
    if (kind == QLatin1String("park") || kind == QLatin1String("grass") || kind == QLatin1String("garden") ||
        kind == QLatin1String("grassland") || kind == QLatin1String("meadow") || kind == QLatin1String("golf_course") ||
        kind == QLatin1String("pitch") || kind == QLatin1String("playground") || kind == QLatin1String("cemetery") ||
        kind == QLatin1String("orchard") || kind == QLatin1String("scrub"))
        return Green;
    if (kind == QLatin1String("farmland"))
        return Farm;
    if (kind == QLatin1String("residential") || kind == QLatin1String("commercial"))
        return BuiltUp;
    if (kind == QLatin1String("industrial") || kind == QLatin1String("aerodrome") || kind == QLatin1String("military") ||
        kind == QLatin1String("school") || kind == QLatin1String("university") || kind == QLatin1String("hospital"))
        return Special;
    return {};
}

QPainterPath pathOf(const TileFeature& feature)
{
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill); // holes are rings inside rings
    const QTransform scale = QTransform::fromScale(S, S);
    for (const QPolygonF& part : feature.parts)
        path.addPolygon(scale.map(part));
    return path;
}

/// The middle of the longest part of a road and its direction there.
bool roadLabel(const TileFeature& road, TileLabel& label)
{
    const QPolygonF* longest = nullptr;
    double best = 0.0;
    for (const QPolygonF& part : road.parts) {
        double length = 0.0;
        for (qsizetype i = 1; i < part.size(); ++i)
            length += QLineF(part[i - 1], part[i]).length();
        if (length > best) {
            best = length;
            longest = &part;
        }
    }
    if (!longest || best < 0.18) // too short to carry a name
        return false;
    double walked = 0.0;
    for (qsizetype i = 1; i < longest->size(); ++i) {
        const QLineF segment((*longest)[i - 1], (*longest)[i]);
        if (walked + segment.length() >= best / 2.0) {
            label.at = segment.pointAt((best / 2.0 - walked) / segment.length());
            double angle = std::atan2(segment.dy(), segment.dx()) * 180.0 / 3.14159265358979;
            if (angle > 90.0)
                angle -= 180.0;
            else if (angle < -90.0)
                angle += 180.0;
            label.angleDeg = angle;
            return QRectF(0, 0, 1, 1).contains(label.at);
        }
        walked += segment.length();
    }
    return false;
}

void paintAreas(QPainter& painter, const VectorTile& tile, int zoom)
{
    painter.setPen(Qt::NoPen);
    for (const char* name : {"landcover", "landuse"}) {
        if (const TileLayer* layer = tile.layer(QLatin1String(name))) {
            for (const TileFeature& feature : layer->features) {
                if (feature.type != GeometryType::Polygon)
                    continue;
                if (const QColor color = landuseColor(feature.tag("kind")); color.isValid()) {
                    painter.setBrush(color);
                    painter.drawPath(pathOf(feature));
                }
            }
        }
    }
    if (const TileLayer* layer = tile.layer(QStringLiteral("water"))) {
        for (const TileFeature& feature : layer->features) {
            if (feature.type == GeometryType::Polygon) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(Water);
                painter.drawPath(pathOf(feature));
            } else if (feature.type == GeometryType::Line) {
                const bool river = feature.tag("kind") == QLatin1String("river");
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(Water, river ? 4.0 : 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                painter.drawPath(pathOf(feature));
            }
        }
    }
    if (zoom >= 14) {
        if (const TileLayer* layer = tile.layer(QStringLiteral("buildings"))) {
            painter.setPen(QPen(Building.darker(112), 0.6));
            painter.setBrush(Building);
            for (const TileFeature& feature : layer->features) {
                if (feature.type == GeometryType::Polygon)
                    painter.drawPath(pathOf(feature));
            }
        }
    }
}

void paintRoads(QPainter& painter, const VectorTile& tile, int zoom, QList<TileLabel>& labels)
{
    const TileLayer* layer = tile.layer(QStringLiteral("roads"));
    if (!layer)
        return;
    const double zoomScale = std::pow(1.45, zoom - 15);
    struct Drawn
    {
        const RoadStyle* style;
        QPainterPath path;
        double width;
    };
    QList<Drawn> roads;
    for (const TileFeature& feature : layer->features) {
        const RoadStyle* style = styleOf(feature);
        if (!style || zoom < style->fromZoom || feature.type != GeometryType::Line)
            continue;
        const bool link = feature.tag("kind_detail").endsWith(QLatin1String("_link"));
        roads.append({style, pathOf(feature), std::max(style->widthAt15 * zoomScale * (link ? 0.65 : 1.0), 0.9)});

        TileLabel label;
        label.name = LocalizedName::fromTags(feature.tags);
        if (!label.name.isEmpty() && style->order >= (zoom >= 15 ? 0 : zoom >= 14 ? 1 : 3) && roadLabel(feature, label)) {
            label.importance = 10 + style->order;
            label.road = true;
            labels.append(label);
        }
    }
    std::stable_sort(roads.begin(), roads.end(),
                     [](const Drawn& a, const Drawn& b) { return a.style->order < b.style->order; });

    painter.setBrush(Qt::NoBrush);
    for (const Drawn& road : roads) {
        if (road.style->casing.isValid() && road.width > 2.0) {
            painter.setPen(QPen(road.style->casing, road.width + 1.6, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
            painter.drawPath(road.path);
        }
    }
    for (const Drawn& road : roads) {
        QPen pen(road.style->fill, road.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        if (road.style == &Path)
            pen.setDashPattern({3.0, 2.0});
        painter.setPen(pen);
        painter.drawPath(road.path);
    }
}

} // namespace

PaintedTile TilePainter::paint(const TileId& id, const QByteArray& data)
{
    PaintedTile result;
    result.image = QImage(ImagePixels, ImagePixels, QImage::Format_RGB32);
    result.image.fill(Background);
    const auto tile = VectorTile::decode(data);
    if (!tile)
        return result;

    QPainter painter(&result.image);
    painter.setRenderHint(QPainter::Antialiasing);
    paintAreas(painter, *tile, id.zoom);
    paintRoads(painter, *tile, id.zoom, result.labels);

    if (const TileLayer* layer = tile->layer(QStringLiteral("boundaries"))) {
        QPen pen(Boundary, 1.4, Qt::DashLine);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        for (const TileFeature& feature : layer->features) {
            const QString kind = feature.tag("kind");
            if (kind == QLatin1String("country") || kind == QLatin1String("region"))
                painter.drawPath(pathOf(feature));
        }
    }
    return result;
}

} // namespace TerraGlide
