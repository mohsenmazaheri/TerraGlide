// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoPoint.h"

#include <QMetaType>

namespace TerraGlide {

enum class CameraMode
{
    Fly,     ///< free flight, arrows + mouse
    Orbit,   ///< rotate around a point
    TopDown, ///< straight down, north up
};

/// The single source of truth the 3D view, the 2D view and the HUD read from.
struct SimulationState
{
    GeoPoint position;      ///< camera / aircraft position (WGS84, ellipsoidal height)
    double headingDeg = 0.0; ///< 0 = north, clockwise, [0, 360)
    double pitchDeg = 0.0;   ///< + nose up, [-90, 90]
    double rollDeg = 0.0;    ///< + right wing down
    double speedMps = 0.0;   ///< ground speed in metres per second
    CameraMode mode = CameraMode::Fly;
    bool paused = false;

    friend constexpr bool operator==(const SimulationState&, const SimulationState&) = default;
};

} // namespace TerraGlide

Q_DECLARE_METATYPE(TerraGlide::GeoPoint)
Q_DECLARE_METATYPE(TerraGlide::SimulationState)
