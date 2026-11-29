// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/geocore/Geodesy.h"

#include "terraglide/geocore/Angles.h"

#include <cmath>

namespace TerraGlide::Wgs84 {

namespace {
constexpr double a = SemiMajorAxisM;
constexpr double b = SemiMinorAxisM;
constexpr double e2 = EccentricitySquared;
constexpr double ep2 = (a * a - b * b) / (b * b); // second eccentricity squared
} // namespace

Ecef toEcef(const GeoPoint& point)
{
    const double lat = degreesToRadians(point.latitudeDeg);
    const double lon = degreesToRadians(point.longitudeDeg);
    const double sinLat = std::sin(lat);
    const double cosLat = std::cos(lat);
    const double n = a / std::sqrt(1.0 - e2 * sinLat * sinLat); // prime vertical radius
    const double h = point.altitudeM;
    return {(n + h) * cosLat * std::cos(lon), (n + h) * cosLat * std::sin(lon), (n * (1.0 - e2) + h) * sinLat};
}

GeoPoint fromEcef(const Ecef& ecef)
{
    const double x = ecef.x;
    const double y = ecef.y;
    const double z = ecef.z;
    const double p = std::hypot(x, y);

    if (p < 1e-9) { // on the polar axis: longitude is undefined, use 0
        return {z >= 0.0 ? 90.0 : -90.0, 0.0, std::abs(z) - b};
    }

    // Heikkinen (1982), as given in Zhu (1994).
    const double f = 54.0 * b * b * z * z;
    const double g = p * p + (1.0 - e2) * z * z - e2 * (a * a - b * b);
    const double c = e2 * e2 * f * p * p / (g * g * g);
    const double s = std::cbrt(1.0 + c + std::sqrt(c * c + 2.0 * c));
    const double k = s + 1.0 + 1.0 / s;
    const double pp = f / (3.0 * k * k * g * g);
    const double q = std::sqrt(1.0 + 2.0 * e2 * e2 * pp);
    const double r0 = -(pp * e2 * p) / (1.0 + q) +
                      std::sqrt(0.5 * a * a * (1.0 + 1.0 / q) - pp * (1.0 - e2) * z * z / (q * (1.0 + q)) -
                                0.5 * pp * p * p);
    const double dp = p - e2 * r0;
    const double u = std::sqrt(dp * dp + z * z);
    const double v = std::sqrt(dp * dp + (1.0 - e2) * z * z);
    const double z0 = b * b * z / (a * v);

    return {radiansToDegrees(std::atan2(z + ep2 * z0, p)), radiansToDegrees(std::atan2(y, x)),
            u * (1.0 - b * b / (a * v))};
}

double chordDistanceM(const GeoPoint& a1, const GeoPoint& b1)
{
    const Ecef pa = toEcef(a1);
    const Ecef pb = toEcef(b1);
    return std::sqrt((pa.x - pb.x) * (pa.x - pb.x) + (pa.y - pb.y) * (pa.y - pb.y) + (pa.z - pb.z) * (pa.z - pb.z));
}

} // namespace TerraGlide::Wgs84
