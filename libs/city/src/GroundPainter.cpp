// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/city/GroundPainter.h"

#include "terraglide/city/City.h"
#include "terraglide/tiles/WebMercator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <QPainter>

namespace TerraGlide {

namespace {

constexpr double LongestShadowM = 90.0;
constexpr int ShadowAlpha = 105;

/// One city tile and where it lies in the image.
struct Placed
{
    City::TilePtr tile;
    QTransform toImage; ///< metres of the tile -> pixels
    QRect cell;         ///< the tile's own area in the image
    QRectF seen;        ///< the image, in metres of the tile
};

QColor areaColor(CityArea::Kind kind)
{
    switch (kind) {
    case CityArea::Kind::Grass:
        return QColor(0x7D, 0x93, 0x55, 185);
    case CityArea::Kind::Wood:
        return QColor(0x5B, 0x75, 0x42, 200);
    case CityArea::Kind::Field:
        return QColor(0x5F, 0x95, 0x4E, 235);
    case CityArea::Kind::Paved:
        return QColor(0xBE, 0xB8, 0xAD, 225);
    case CityArea::Kind::Water:
        return QColor(0x3F, 0x66, 0x70, 235);
    case CityArea::Kind::Pool:
        return QColor(0x4F, 0xB2, 0xC4, 245);
    }
    return {};
}

struct RoadLook
{
    QColor surface;
    QColor edge; ///< pavement on both sides; invalid = none
    double edgeM = 0.0;
};

RoadLook roadLook(CityRoad::Kind kind)
{
    switch (kind) {
    case CityRoad::Kind::Stream:
        return {QColor(0x46, 0x6B, 0x70, 225), {}};
    case CityRoad::Kind::Rail:
        return {QColor(0x7C, 0x72, 0x68, 230), {}};
    case CityRoad::Kind::Track:
        return {QColor(0xB3, 0xA0, 0x83, 190), {}};
    case CityRoad::Kind::Footway:
        return {QColor(0xC9, 0xC2, 0xB4, 220), {}};
    case CityRoad::Kind::Service:
        return {QColor(0x80, 0x80, 0x80, 235), {}};
    case CityRoad::Kind::Street:
        return {QColor(0x6E, 0x70, 0x72), QColor(0xB7, 0xB1, 0xA6, 235), 1.6};
    case CityRoad::Kind::Main:
        return {QColor(0x5F, 0x61, 0x65), QColor(0xC0, 0xBA, 0xAF, 240), 2.4};
    case CityRoad::Kind::Motorway:
        return {QColor(0x59, 0x5B, 0x5F), QColor(0x97, 0x96, 0x92, 240), 1.2};
    }
    return {};
}

/// Fine grain, so that the ground does not look like plastic from near.
const QImage& grain()
{
    static const QImage image = [] {
        constexpr int Size = 256;
        QImage result(Size, Size, QImage::Format_ARGB32_Premultiplied);
        CityRandom random(4711);
        for (int y = 0; y < Size; ++y) {
            auto* line = reinterpret_cast<QRgb*>(result.scanLine(y));
            for (int x = 0; x < Size; ++x) {
                const double value = random.real(-1.0, 1.0) * random.real();
                line[x] = qPremultiply(value < 0.0 ? qRgba(20, 18, 14, static_cast<int>(-value * 70.0))
                                                   : qRgba(255, 250, 235, static_cast<int>(value * 60.0)));
            }
        }
        return result;
    }();
    return image;
}

/// Walks along a line and calls back every `step` metres with the place and the unit direction.
template <typename Handler> void along(const QPolygonF& line, double start, double step, Handler&& handler)
{
    double walked = 0.0;
    double next = start;
    for (qsizetype i = 1; i < line.size(); ++i) {
        const QPointF delta = line[i] - line[i - 1];
        const double length = std::hypot(delta.x(), delta.y());
        if (length < 0.01)
            continue;
        const QPointF direction = delta / length;
        for (; next < walked + length; next += step)
            handler(line[i - 1] + direction * (next - walked), direction);
        walked += length;
    }
}

/// Yards and pavements: the ground around buildings loses the blurred patches of the satellite image, more
/// so close to the walls. Painted small and scaled up, which is fast and makes the edges soft.
void paintYards(QPainter& painter, const QList<Placed>& tiles, int pixels)
{
    constexpr int Shrink = 4;
    constexpr int Margin = 4; // the smooth scaling needs neighbours at the border of the image
    const int size = pixels / Shrink + 2 * Margin;
    const QTransform toSheet =
        QTransform::fromScale(1.0 / Shrink, 1.0 / Shrink) * QTransform::fromTranslate(Margin, Margin);
    painter.setTransform({});
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    for (const auto& [reachM, opacity] : {std::pair{70.0, 0.35}, {28.0, 0.35}, {9.0, 0.40}}) {
        QImage sheet(size, size, QImage::Format_ARGB32_Premultiplied);
        sheet.fill(Qt::transparent);
        QPainter wide(&sheet);
        wide.setRenderHint(QPainter::Antialiasing);
        wide.setBrush(QColor(0xA5, 0x9E, 0x92));
        wide.setPen(QPen(wide.brush(), reachM * 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        for (const Placed& item : tiles) {
            const QRectF near = item.seen.adjusted(-reachM, -reachM, reachM, reachM);
            wide.setTransform(item.toImage * toSheet);
            for (const CityBuilding& building : item.tile->buildings) {
                if (building.box.intersects(near)) // the bounding box is close enough for a soft patch
                    wide.drawRect(building.box);
            }
        }
        wide.end();
        painter.setOpacity(opacity);
        painter.drawImage(QRectF(-Margin * Shrink, -Margin * Shrink, size * Shrink, size * Shrink), sheet);
    }
    painter.setOpacity(1.0);
}

void paintAreas(QPainter& painter, const Placed& placed, double metresPerPixel)
{
    for (const CityArea& area : placed.tile->areas) {
        if (!area.box.intersects(placed.seen))
            continue;
        painter.setPen(Qt::NoPen);
        painter.setBrush(areaColor(area.kind));
        painter.drawPath(area.path);
        if (area.kind == CityArea::Kind::Field && metresPerPixel < 1.3) {
            painter.setPen(QPen(QColor(255, 255, 255, 200), 0.35));
            painter.setBrush(Qt::NoBrush);
            painter.drawPath(area.path);
        }
    }
}

void paintRoads(QPainter& painter, const Placed& placed, double metresPerPixel)
{
    QList<const CityRoad*> roads;
    for (const CityRoad& road : placed.tile->roads) {
        const bool small = road.kind == CityRoad::Kind::Footway || road.kind == CityRoad::Kind::Track ||
                           road.kind == CityRoad::Kind::Service;
        if (road.box.intersects(placed.seen) && !(small && metresPerPixel > 3.0) &&
            !(road.kind == CityRoad::Kind::Street && metresPerPixel > 7.0))
            roads.append(&road);
    }
    painter.setBrush(Qt::NoBrush);
    for (const CityRoad* road : std::as_const(roads)) {
        const RoadLook look = roadLook(road->kind);
        if (!look.edge.isValid() || metresPerPixel > 3.0)
            continue;
        painter.setPen(
            QPen(look.edge, road->widthM + 2.0 * look.edgeM, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
        painter.drawPath(road->path);
    }
    for (const CityRoad* road : std::as_const(roads)) {
        painter.setPen(
            QPen(roadLook(road->kind).surface, road->widthM, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(road->path);
    }
    if (metresPerPixel > 1.3)
        return;
    for (const CityRoad* road : std::as_const(roads)) { // lane marks, sleepers
        if (road->kind == CityRoad::Kind::Main || road->kind == CityRoad::Kind::Motorway) {
            const int lanes = std::max(2, static_cast<int>(road->widthM / 3.4));
            const double lane = road->widthM / lanes;
            painter.setPen(QPen(QColor(255, 255, 255, 190), 0.22, Qt::SolidLine, Qt::FlatCap));
            for (const QPolygonF& line : road->lines) {
                along(line, 2.0, 9.0, [&](const QPointF& at, const QPointF& direction) {
                    const QPointF side(direction.y(), -direction.x());
                    for (int i = 1; i < lanes; ++i) {
                        const QPointF start = at + side * (i * lane - road->widthM / 2.0);
                        painter.drawLine(start, start + direction * 3.5);
                    }
                });
            }
        } else if (road->kind == CityRoad::Kind::Rail) {
            painter.setPen(QPen(QColor(0x50, 0x48, 0x42), 0.3, Qt::SolidLine, Qt::FlatCap));
            for (const QPolygonF& line : road->lines) {
                along(line, 0.0, 1.6, [&](const QPointF& at, const QPointF& direction) {
                    const QPointF side = QPointF(direction.y(), -direction.x()) * 1.25;
                    painter.drawLine(at - side, at + side);
                });
            }
        }
    }
}

void paintCars(QPainter& painter, const Placed& placed)
{
    static constexpr std::array<QRgb, 9> Colors{0xFFF4F4F2, 0xFFE9E9E6, 0xFFDADBDC, 0xFF9DA1A5, 0xFF55585C,
                                                0xFF232528, 0xFF9C2A24, 0xFF2F4F7F, 0xFFC9A227};
    for (qsizetype r = 0; r < placed.tile->roads.size(); ++r) {
        const CityRoad& road = placed.tile->roads[r];
        const bool big = road.kind == CityRoad::Kind::Main || road.kind == CityRoad::Kind::Motorway;
        if ((!big && road.kind != CityRoad::Kind::Street) || road.widthM > 15.0 ||
            !road.box.intersects(placed.seen))
            continue;
        CityRandom random(static_cast<std::uint32_t>(qHashMulti(3, placed.tile->id.x, placed.tile->id.y, r)));
        const double share = big ? 0.30 : 0.20;
        for (const QPolygonF& line : road.lines) {
            along(line, random.real(0.0, 9.0), 9.0, [&](const QPointF& at, const QPointF& direction) {
                const QPointF side(direction.y(), -direction.x());
                for (const double lane : {-0.33, 0.33}) {
                    const bool here = random.real() < share;
                    const QRgb color =
                        Colors[static_cast<size_t>(random.integer(0, static_cast<int>(Colors.size()) - 1))];
                    const double shift = random.real(-2.0, 2.0);
                    const QPointF middle = at + direction * shift + side * (lane * road.widthM);
                    if (!here || !placed.seen.adjusted(-5, -5, 5, 5).contains(middle))
                        continue;
                    const auto box = [&](double length, double width, const QPointF& offset) {
                        const QPointF a = direction * (length / 2.0);
                        const QPointF b = side * (width / 2.0);
                        const QPointF m = middle + offset;
                        return QPolygonF{m - a - b, m + a - b, m + a + b, m - a + b};
                    };
                    painter.setBrush(QColor(0, 0, 0, 90));
                    painter.drawPolygon(box(4.5, 1.9, GroundPainter::ShadowPerMetre * 1.1));
                    painter.setBrush(QColor::fromRgb(color));
                    painter.drawPolygon(box(4.4, 1.8, {}));
                    painter.setBrush(QColor(0x2A, 0x33, 0x3B, 200));
                    painter.drawPolygon(box(2.3, 1.5, {}));
                }
            });
        }
    }
}

/// Dark copies of everything tall, moved away from the sun. Drawn opaque on a sheet of their own, so that
/// overlapping shadows do not add up.
void paintShadows(QPainter& painter, const Placed& placed, double metresPerPixel)
{
    const QRectF near =
        placed.seen.adjusted(-LongestShadowM, -LongestShadowM, LongestShadowM, LongestShadowM);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);
    for (const CityBuilding& building : placed.tile->buildings) {
        if (!building.box.intersects(near))
            continue;
        if (building.fromM >= LongestShadowM)
            continue;
        const QPointF shift = GroundPainter::ShadowPerMetre * std::min(building.heightM, LongestShadowM);
        painter.drawPolygon(building.outline.translated(GroundPainter::ShadowPerMetre * building.fromM));
        painter.drawPolygon(building.outline.translated(shift));
        const qsizetype count = building.outline.size();
        for (qsizetype i = 0; i < count; ++i) {
            const QPointF& a = building.outline[i];
            const QPointF& b = building.outline[(i + 1) % count];
            const std::array<QPointF, 4> side{a, b, b + shift, a + shift};
            painter.drawConvexPolygon(side.data(), static_cast<int>(side.size()));
        }
    }
    if (metresPerPixel > 2.6)
        return;
    for (const CityTree& tree : placed.tile->trees) {
        if (!near.contains(tree.at))
            continue;
        const double radius = tree.heightM * 0.27;
        painter.drawEllipse(tree.at + GroundPainter::ShadowPerMetre * (tree.heightM * 0.55), radius, radius);
    }
}

} // namespace

QImage GroundPainter::paint(const City& city, const QRectF& world, int pixels)
{
    QImage image(pixels, pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const double count = std::exp2(CityTile::Zoom);
    const double latitude = WebMercator::fromWorld(world.center()).latitudeDeg;
    const double tileM = WebMercator::metresPerWorldUnit(latitude) / count;
    const double metresPerPixel = world.width() * count * tileM / pixels;
    const double margin = LongestShadowM / tileM; // shadows and yards reach in from outside

    const QRectF tiles(world.x() * count, world.y() * count, world.width() * count, world.height() * count);
    const QTransform toPixels = QTransform::fromTranslate(-tiles.x(), -tiles.y()) *
                                QTransform::fromScale(pixels / tiles.width(), pixels / tiles.height());
    QList<Placed> placed;
    for (int y = static_cast<int>(std::floor(tiles.top() - margin)); y < tiles.bottom() + margin; ++y) {
        for (int x = static_cast<int>(std::floor(tiles.left() - margin)); x < tiles.right() + margin; ++x) {
            Placed item;
            item.tile = city.tile(x, y);
            if (!item.tile)
                continue;
            const QSizeF size = item.tile->sizeM;
            item.toImage =
                QTransform(1.0 / size.width(), 0, 0, -1.0 / size.height(), x + 0.5, y + 0.5) * toPixels;
            const QPoint from = toPixels.map(QPointF(x, y)).toPoint();
            const QPoint to = toPixels.map(QPointF(x + 1, y + 1)).toPoint();
            item.cell = QRect(from, QSize(to.x() - from.x(), to.y() - from.y())); // whole pixels: no seams
            item.seen = item.toImage.inverted().mapRect(QRectF(image.rect()));
            placed.append(item);
        }
    }
    if (placed.isEmpty())
        return image;

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    paintYards(painter, placed, pixels);
    for (const Placed& item : std::as_const(placed)) {
        painter.setTransform({});
        painter.setClipRect(item.cell); // neighbours repeat what lies on the edge
        painter.setTransform(item.toImage);
        paintAreas(painter, item, metresPerPixel);
        paintRoads(painter, item, metresPerPixel);
        if (metresPerPixel < 1.3) {
            painter.setPen(Qt::NoPen);
            paintCars(painter, item);
        }
    }
    painter.setTransform({});
    painter.setClipping(false);

    if (metresPerPixel < 5.0) {
        QImage shadows(image.size(), QImage::Format_ARGB32_Premultiplied);
        shadows.fill(Qt::transparent);
        QPainter dark(&shadows);
        dark.setRenderHint(QPainter::Antialiasing, metresPerPixel < 2.6);
        for (const Placed& item : std::as_const(placed)) {
            dark.setTransform(item.toImage);
            paintShadows(dark, item, metresPerPixel);
        }
        dark.end();
        painter.setOpacity(ShadowAlpha / 255.0);
        painter.drawImage(0, 0, shadows);
        painter.setOpacity(1.0);
        painter.fillRect(image.rect(), QBrush(grain()));
    }
    return image;
}

} // namespace TerraGlide
