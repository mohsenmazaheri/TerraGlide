// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/maps/MapArea.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace TerraGlide {

namespace {
constexpr double KmPerDegree = 111.32;

double kmPerDegreeOfLongitude(double latitudeDeg)
{
    return KmPerDegree * std::cos(latitudeDeg * std::numbers::pi / 180.0);
}
} // namespace

double sideKm(MapSize size)
{
    switch (size) {
    case MapSize::Small:
        return 16.0;
    case MapSize::Medium:
        return 28.0;
    case MapSize::Large:
        return 44.0;
    }
    return 28.0;
}

GeoBounds boundsAround(const GeoPoint& center, MapSize size)
{
    const double half = sideKm(size) / 2.0;
    const double dy = half / KmPerDegree;
    const double dx = half / kmPerDegreeOfLongitude(center.latitudeDeg);
    return {std::max(-180.0, center.longitudeDeg - dx), std::max(-85.0, center.latitudeDeg - dy),
            std::min(180.0, center.longitudeDeg + dx), std::min(85.0, center.latitudeDeg + dy)};
}

MapSize sizeFor(const MapArea& area)
{
    const GeoPoint& c = area.center;
    const double wide = 2.0 * std::max(area.bounds.east - c.longitudeDeg, c.longitudeDeg - area.bounds.west) *
                        kmPerDegreeOfLongitude(c.latitudeDeg);
    const double high =
        2.0 * std::max(area.bounds.north - c.latitudeDeg, c.latitudeDeg - area.bounds.south) * KmPerDegree;
    for (const MapSize size : {MapSize::Small, MapSize::Medium}) {
        if (std::max(wide, high) <= sideKm(size))
            return size;
    }
    return MapSize::Large;
}

} // namespace TerraGlide
