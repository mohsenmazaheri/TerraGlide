// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoPoint.h"

#include <QMetaType>

#include <optional>

namespace TerraGlide {

enum class CameraMode
{
    Fly,     ///< behind and above the wing
    Pilot,   ///< the pilot's own view
    Orbit,   ///< free look around the glider
    TopDown, ///< straight down, north up
};

/// The single source of truth the 3D view, the 2D view and the HUD read from.
struct SimulationState
{
    GeoPoint position;             ///< glider position (WGS84, ellipsoidal height)
    double headingDeg = 0.0;       ///< where the wing points: 0 = north, clockwise, [0, 360)
    double pitchDeg = 0.0;         ///< + nose up, [-90, 90]
    double rollDeg = 0.0;          ///< + right wing down
    double speedMps = 0.0;         ///< ground speed in metres per second
    double verticalSpeedMps = 0.0; ///< + climbing
    std::optional<double> heightAboveGroundM; ///< unknown until the terrain under the glider is loaded
    CameraMode mode = CameraMode::Fly;
    bool paused = false;
    bool atMapEdge = false; ///< held back at the border of the map

    friend bool operator==(const SimulationState&, const SimulationState&) = default;
};

} // namespace TerraGlide

Q_DECLARE_METATYPE(TerraGlide::GeoPoint)
Q_DECLARE_METATYPE(TerraGlide::SimulationState)
