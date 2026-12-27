// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"
#include "terraglide/tiles/TileId.h"
#include "terraglide/tiles/VectorTile.h"

#include <cstdint>
#include <QList>
#include <QPainterPath>
#include <QPolygonF>
#include <QSizeF>

namespace TerraGlide {

// All coordinates of a city tile are metres from the middle of the tile, x to the east, y to the north.

struct CityBuilding
{
    QPolygonF outline;      ///< counter-clockwise, first point not repeated
    QList<QPolygonF> holes; ///< clockwise courtyards
    QRectF box;
    double heightM = 0.0;   ///< of the top, above the ground
    double fromM = 0.0;     ///< of the underside; more than 0 for the upper parts of a tower
    bool bareShaft = false; ///< the shaft or mast of a very tall tower: concrete without windows
    std::uint32_t seed = 0; ///< picks colours and details, the same every time
};

struct CityTree
{
    QPointF at;
    double heightM = 0.0;
    std::uint32_t seed = 0;
};

struct CityArea
{
    enum class Kind
    {
        Grass,
        Wood,
        Field, ///< sports pitch
        Paved,
        Water,
        Pool,
    };
    Kind kind = Kind::Grass;
    QPainterPath path;
    QRectF box;
};

struct CityRoad
{
    enum class Kind // painted in this order
    {
        Rail,
        Track,
        Footway,
        Service,
        Street,
        Main,
        Motorway,
        Stream,
    };
    Kind kind = Kind::Street;
    double widthM = 0.0;
    QList<QPolygonF> lines;
    QPainterPath path;
    QRectF box;
};

/// What stands on one zoom 15 tile of the basemap (about 900 m wide): the content of the 3D city.
struct CityTile
{
    static constexpr int Zoom = 15;

    TileId id;
    QSizeF sizeM; ///< true size on the ellipsoid
    QList<CityBuilding> buildings;
    QList<CityTree> trees;
    QList<CityArea> areas;
    QList<CityRoad> roads;

    /// `buildings` is a tile of the optional buildings file; without it the basemap's buildings are used.
    /// Landmarks that OpenStreetMap describes in parts (Milad Tower) are always built from the basemap.
    /// Heights that the map does not know are guessed from the size of the building and `style`. With
    /// CityStyle::inventHouses, streets without any mapped buildings get made-up houses on both sides.
    static CityTile build(const TileId& id, const VectorTile& basemap, const VectorTile* buildings,
                          const CityStyle& style);

    /// The tallest building standing at a point; nullptr when there is none.
    [[nodiscard]] const CityBuilding* buildingAt(const QPointF& point) const;
};

/// Repeatable random numbers: the city must look the same at every visit and in every thread.
class CityRandom
{
public:
    explicit CityRandom(std::uint32_t seed) : m_state(seed * 0x9E3779B97F4A7C15ULL + 0xD1B54A32D192ED03ULL) {}

    std::uint32_t next();
    /// Evenly distributed in [low, high).
    double real(double low = 0.0, double high = 1.0);
    int integer(int low, int high); ///< both ends included

private:
    std::uint64_t m_state;
};

/// Cuts a polygon with holes into triangles: indices into the outline followed by the holes in order.
[[nodiscard]] QList<int> triangulate(const QPolygonF& outline, const QList<QPolygonF>& holes);

} // namespace TerraGlide
