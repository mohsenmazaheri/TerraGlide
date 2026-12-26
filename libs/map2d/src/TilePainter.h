// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "MapViewport.h"
#include "terraglide/tiles/LabelText.h"

#include <QImage>
#include <QList>

namespace TerraGlide {

/// A road or place name found while painting a tile; drawn later, over all tiles.
struct TileLabel
{
    LocalizedName name;
    QPointF at;           ///< in [0, 1] across the tile
    double angleDeg = 0;  ///< along the road, never upside down; 0 for places
    int importance = 0;
    bool road = false;
    bool water = false;
};

struct PaintedTile
{
    QImage image;
    QList<TileLabel> labels;
};

/// Draws one vector tile (Protomaps basemap schema) into an image. Safe to call from any thread.
class TilePainter
{
public:
    static constexpr int ImagePixels = 512;

    /// `data` is the uncompressed tile; empty or damaged data gives a plain background.
    static PaintedTile paint(const TileId& id, const QByteArray& data);
};

} // namespace TerraGlide
