// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "MapViewport.h"

#include "terraglide/tiles/WebMercator.h"

#include <QHashFunctions>

#include <algorithm>
#include <cmath>

namespace TerraGlide {

size_t qHash(const TileId& id, size_t seed)
{
    return qHashMulti(seed, id.zoom, id.x, id.y);
}

double MapViewport::worldPixels() const
{
    return TilePixels * std::pow(2.0, m_zoom);
}

void MapViewport::setCenter(const GeoPoint& center)
{
    m_center = WebMercator::toWorld(center.latitudeDeg, center.longitudeDeg);
}

void MapViewport::setZoom(double zoom, double minimum, double maximum)
{
    m_zoom = std::clamp(zoom, minimum, maximum);
}

void MapViewport::zoomAt(const QPointF& anchor, double zoom, double minimum, double maximum)
{
    const QPointF offset = anchor - QPointF(m_size.width() / 2.0, m_size.height() / 2.0);
    const QPointF under = m_center + offset / worldPixels();
    setZoom(zoom, minimum, maximum);
    m_center = under - offset / worldPixels();
}

void MapViewport::pan(const QPointF& pixels)
{
    m_center -= pixels / worldPixels();
}

GeoPoint MapViewport::center() const
{
    return WebMercator::fromWorld(m_center);
}

double MapViewport::metresPerPixel() const
{
    return WebMercator::metresPerWorldUnit(center().latitudeDeg) / worldPixels();
}

QPointF MapViewport::toScreen(const GeoPoint& point) const
{
    return (WebMercator::toWorld(point.latitudeDeg, point.longitudeDeg) - m_center) * worldPixels() +
           QPointF(m_size.width() / 2.0, m_size.height() / 2.0);
}

GeoPoint MapViewport::toGeo(const QPointF& screen) const
{
    return WebMercator::fromWorld(m_center +
                                  (screen - QPointF(m_size.width() / 2.0, m_size.height() / 2.0)) / worldPixels());
}

QList<TileId> MapViewport::visibleTiles(int minimumZoom, int maximumZoom) const
{
    const int zoom = std::clamp(static_cast<int>(std::lround(m_zoom)), minimumZoom, maximumZoom);
    const int count = 1 << zoom;
    const QPointF half(m_size.width() / 2.0 / worldPixels(), m_size.height() / 2.0 / worldPixels());
    const auto index = [count](double world) {
        return std::clamp(static_cast<int>(std::floor(world * count)), 0, count - 1);
    };
    QList<TileId> tiles;
    for (int y = index(m_center.y() - half.y()); y <= index(m_center.y() + half.y()); ++y) {
        for (int x = index(m_center.x() - half.x()); x <= index(m_center.x() + half.x()); ++x)
            tiles.append({zoom, x, y});
    }
    return tiles;
}

QRectF MapViewport::tileRect(const TileId& tile) const
{
    const double count = 1 << tile.zoom;
    const double pixels = worldPixels() / count;
    const QPointF topLeft = (QPointF(tile.x, tile.y) / count - m_center) * worldPixels() +
                            QPointF(m_size.width() / 2.0, m_size.height() / 2.0);
    return {topLeft, QSizeF(pixels, pixels)};
}

} // namespace TerraGlide
