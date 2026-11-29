// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

namespace TerraGlide {

/// A position on WGS84: latitude/longitude in degrees, altitude in metres above the ellipsoid
/// (GPS height). Heights above mean sea level (EGM2008, as in Copernicus DEM) differ by the geoid
/// undulation, which is converted elsewhere.
struct GeoPoint
{
    double latitudeDeg = 0.0;
    double longitudeDeg = 0.0;
    double altitudeM = 0.0;

    [[nodiscard]] constexpr bool isValid() const
    {
        return latitudeDeg >= -90.0 && latitudeDeg <= 90.0 && longitudeDeg >= -180.0 && longitudeDeg <= 180.0;
    }

    friend constexpr bool operator==(const GeoPoint&, const GeoPoint&) = default;
};

/// Earth-centred, Earth-fixed coordinates in metres.
struct Ecef
{
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

/// Local east/north/up offsets in metres from a reference point.
struct Enu
{
    double east = 0.0;
    double north = 0.0;
    double up = 0.0;
};

} // namespace TerraGlide
