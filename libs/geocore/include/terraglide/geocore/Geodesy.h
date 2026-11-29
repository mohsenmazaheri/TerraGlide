// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoPoint.h"

namespace TerraGlide::Wgs84 {

inline constexpr double SemiMajorAxisM = 6378137.0;
inline constexpr double Flattening = 1.0 / 298.257223563;
inline constexpr double SemiMinorAxisM = SemiMajorAxisM * (1.0 - Flattening);
inline constexpr double EccentricitySquared = Flattening * (2.0 - Flattening);

/// Geodetic (lat, lon, ellipsoidal height) to ECEF.
Ecef toEcef(const GeoPoint& point);

/// ECEF to geodetic, exact closed form (Heikkinen); sub-millimetre for points near the Earth's surface.
GeoPoint fromEcef(const Ecef& ecef);

/// Straight-line (chord) distance between two points in metres.
double chordDistanceM(const GeoPoint& a, const GeoPoint& b);

} // namespace TerraGlide::Wgs84
