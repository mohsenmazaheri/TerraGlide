// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/geocore/LocalFrame.h"

#include "terraglide/geocore/Angles.h"
#include "terraglide/geocore/Geodesy.h"

#include <cmath>

namespace TerraGlide {

LocalFrame::LocalFrame(const GeoPoint& origin)
    : m_origin(origin), m_originEcef(Wgs84::toEcef(origin)),
      m_sinLat(std::sin(degreesToRadians(origin.latitudeDeg))),
      m_cosLat(std::cos(degreesToRadians(origin.latitudeDeg))),
      m_sinLon(std::sin(degreesToRadians(origin.longitudeDeg))),
      m_cosLon(std::cos(degreesToRadians(origin.longitudeDeg)))
{
}

Enu LocalFrame::toEnu(const Ecef& ecef) const
{
    const double dx = ecef.x - m_originEcef.x;
    const double dy = ecef.y - m_originEcef.y;
    const double dz = ecef.z - m_originEcef.z;
    return {-m_sinLon * dx + m_cosLon * dy,
            -m_sinLat * m_cosLon * dx - m_sinLat * m_sinLon * dy + m_cosLat * dz,
            m_cosLat * m_cosLon * dx + m_cosLat * m_sinLon * dy + m_sinLat * dz};
}

Enu LocalFrame::toEnu(const GeoPoint& point) const
{
    return toEnu(Wgs84::toEcef(point));
}

Ecef LocalFrame::toEcef(const Enu& enu) const
{
    // Transpose of the rotation in toEnu.
    const double dx = -m_sinLon * enu.east - m_sinLat * m_cosLon * enu.north + m_cosLat * m_cosLon * enu.up;
    const double dy = m_cosLon * enu.east - m_sinLat * m_sinLon * enu.north + m_cosLat * m_sinLon * enu.up;
    const double dz = m_cosLat * enu.north + m_sinLat * enu.up;
    return {m_originEcef.x + dx, m_originEcef.y + dy, m_originEcef.z + dz};
}

GeoPoint LocalFrame::toGeo(const Enu& enu) const
{
    return Wgs84::fromEcef(toEcef(enu));
}

} // namespace TerraGlide
