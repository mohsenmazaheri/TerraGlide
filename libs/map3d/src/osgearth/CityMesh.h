// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "osgearth/TerrainHeights.h"
#include "terraglide/city/City.h"

#include <osg/Geometry>
#include <osg/ref_ptr>

namespace TerraGlide {

/// Turns the buildings or trees of a city tile into one mesh. Plain data work: safe on any thread.
/// Coordinates: east, north, up from the middle of the tile at the height of the ellipsoid.
class CityMesh
{
public:
    static osg::ref_ptr<osg::Geometry> buildings(const CityTile& tile, const CityStyle& style,
                                                 const TerrainHeights& heights);
    static osg::ref_ptr<osg::Geometry> trees(const CityTile& tile, const TerrainHeights& heights);

    /// Middle of the tile on the ellipsoid.
    static GeoPoint origin(const CityTile& tile);
    static GeoPoint toGeo(const CityTile& tile, const QPointF& metres);
    /// The ground a building stands on: the lowest of its corners.
    static std::optional<double> baseHeight(const CityTile& tile, const CityBuilding& building,
                                            const TerrainHeights& heights);
};

} // namespace TerraGlide
