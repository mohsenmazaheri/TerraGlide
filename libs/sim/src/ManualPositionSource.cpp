// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/sim/ManualPositionSource.h"

#include <cmath>

namespace TerraGlide {

bool ManualPositionSource::setPosition(const GeoPoint& position)
{
    if (!position.isValid() || !std::isfinite(position.altitudeM))
        return false;
    m_position = position;
    m_hasPosition = true;
    emit positionChanged(m_position);
    return true;
}

} // namespace TerraGlide
