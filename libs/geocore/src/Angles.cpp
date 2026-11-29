// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/geocore/Angles.h"

#include <cmath>

namespace TerraGlide {

double normalizeDegrees360(double degrees)
{
    double wrapped = std::fmod(degrees, 360.0);
    if (wrapped < 0.0)
        wrapped += 360.0;
    return wrapped >= 360.0 ? 0.0 : wrapped; // fmod rounding can land exactly on 360
}

double normalizeDegrees180(double degrees)
{
    return normalizeDegrees360(degrees + 180.0) - 180.0;
}

double angleDifferenceDegrees(double from, double to)
{
    return normalizeDegrees180(to - from);
}

} // namespace TerraGlide
