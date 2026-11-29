// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoPoint.h"

namespace TerraGlide {

/// East-north-up tangent frame at an origin on WGS84. The flight model moves the camera in this
/// frame (metres) and converts back to geodetic coordinates.
class LocalFrame
{
public:
    explicit LocalFrame(const GeoPoint& origin);

    [[nodiscard]] const GeoPoint& origin() const { return m_origin; }

    [[nodiscard]] Enu toEnu(const Ecef& ecef) const;
    [[nodiscard]] Enu toEnu(const GeoPoint& point) const;
    [[nodiscard]] Ecef toEcef(const Enu& enu) const;
    [[nodiscard]] GeoPoint toGeo(const Enu& enu) const;

private:
    GeoPoint m_origin;
    Ecef m_originEcef;
    double m_sinLat;
    double m_cosLat;
    double m_sinLon;
    double m_cosLon;
};

} // namespace TerraGlide
