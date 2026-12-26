// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoPoint.h"

#include <QList>
#include <QPointF>
#include <QRectF>
#include <QSize>

namespace TerraGlide {

struct TileId
{
    int zoom = 0;
    int x = 0;
    int y = 0;

    friend bool operator==(const TileId&, const TileId&) = default;
};
size_t qHash(const TileId& id, size_t seed = 0);

/// Which part of the web-mercator world a widget shows: centre, zoom (fractional) and size in pixels.
class MapViewport
{
public:
    static constexpr double TilePixels = 256.0; ///< on-screen size of a tile at a whole zoom level

    void setSize(const QSize& size) { m_size = size; }
    void setCenter(const GeoPoint& center);
    void setZoom(double zoom, double minimum, double maximum);
    /// Zooms while keeping the place under `anchor` (pixels) where it is.
    void zoomAt(const QPointF& anchor, double zoom, double minimum, double maximum);
    void pan(const QPointF& pixels);

    [[nodiscard]] double zoom() const { return m_zoom; }
    [[nodiscard]] QSize size() const { return m_size; }
    [[nodiscard]] GeoPoint center() const;
    [[nodiscard]] double metresPerPixel() const;

    [[nodiscard]] QPointF toScreen(const GeoPoint& point) const;
    [[nodiscard]] GeoPoint toGeo(const QPointF& screen) const;

    /// The tiles covering the view at the best zoom the data has, and where a tile goes on screen.
    [[nodiscard]] QList<TileId> visibleTiles(int minimumZoom, int maximumZoom) const;
    [[nodiscard]] QRectF tileRect(const TileId& tile) const;

private:
    [[nodiscard]] double worldPixels() const;

    QSize m_size{1, 1};
    QPointF m_center{0.5, 0.5};
    double m_zoom = 12.0;
};

} // namespace TerraGlide
