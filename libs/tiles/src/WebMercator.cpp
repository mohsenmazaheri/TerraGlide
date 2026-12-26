// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/tiles/WebMercator.h"

#include "terraglide/geocore/Angles.h"
#include "terraglide/geocore/Geodesy.h"

#include <algorithm>
#include <cmath>

namespace TerraGlide::WebMercator {

namespace {
constexpr double MaximumLatitude = 85.05112878;
constexpr double Pi = std::numbers::pi;
} // namespace

QPointF toWorld(double latitudeDeg, double longitudeDeg)
{
    const double lat = degreesToRadians(std::clamp(latitudeDeg, -MaximumLatitude, MaximumLatitude));
    return {(longitudeDeg + 180.0) / 360.0, (1.0 - std::asinh(std::tan(lat)) / Pi) / 2.0};
}

GeoPoint fromWorld(const QPointF& world)
{
    return {radiansToDegrees(std::atan(std::sinh(Pi * (1.0 - 2.0 * world.y())))), world.x() * 360.0 - 180.0, 0.0};
}

double metresPerWorldUnit(double latitudeDeg)
{
    return 2.0 * Pi * Wgs84::SemiMajorAxisM * std::cos(degreesToRadians(latitudeDeg));
}

} // namespace TerraGlide::WebMercator
