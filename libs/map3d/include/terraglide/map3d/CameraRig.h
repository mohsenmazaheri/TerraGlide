// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoPoint.h"
#include "terraglide/sim/SimulationState.h"

namespace TerraGlide {

/// Where the camera is and what it looks at, in metres east/north/up of the glider.
struct CameraView
{
    Enu eye;
    Enu target;
    Enu up;
};

/// Turns the glider's state and the user's mouse into a camera view for every CameraMode. Knows no 3D
/// engine, so it is easy to test.
class CameraRig
{
public:
    /// The user turns the view (degrees); in every mode except TopDown.
    void rotate(double yawDeg, double pitchDeg);
    /// Moves closer (positive steps) or further away.
    void zoom(double steps);
    void resetLook();

    /// Lets the chase camera swing behind the glider with a short delay instead of being glued to it.
    void follow(double headingDeg, double seconds);
    /// Jumps straight behind the glider (after a teleport).
    void snapTo(double headingDeg);

    [[nodiscard]] CameraView view(const SimulationState& state) const;

private:
    double m_yawDeg = 0.0;
    double m_pitchDeg = 0.0;
    double m_zoom = 1.0; ///< distance factor
    double m_followHeadingDeg = 0.0;
};

} // namespace TerraGlide
