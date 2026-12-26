// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoPoint.h"

namespace TerraGlide {

/// A longitude/latitude rectangle in degrees (WGS84). Does not cross the date line.
struct GeoBounds
{
    double west = 0.0;
    double south = 0.0;
    double east = 0.0;
    double north = 0.0;

    [[nodiscard]] constexpr bool isValid() const
    {
        return west >= -180.0 && east <= 180.0 && south >= -90.0 && north <= 90.0 && west < east && south < north;
    }

    [[nodiscard]] constexpr bool contains(const GeoPoint& point) const
    {
        return point.longitudeDeg >= west && point.longitudeDeg <= east && point.latitudeDeg >= south &&
               point.latitudeDeg <= north;
    }

    [[nodiscard]] constexpr GeoPoint center() const { return {(south + north) / 2.0, (west + east) / 2.0, 0.0}; }

    /// The same rectangle with `fraction` of its size cut off on every side.
    [[nodiscard]] constexpr GeoBounds shrunk(double fraction) const
    {
        const double dx = (east - west) * fraction;
        const double dy = (north - south) * fraction;
        return {west + dx, south + dy, east - dx, north - dy};
    }

    /// `point` moved to the nearest position inside the rectangle (altitude unchanged).
    [[nodiscard]] constexpr GeoPoint clamped(GeoPoint point) const
    {
        const auto clamp = [](double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); };
        point.longitudeDeg = clamp(point.longitudeDeg, west, east);
        point.latitudeDeg = clamp(point.latitudeDeg, south, north);
        return point;
    }
};

} // namespace TerraGlide
