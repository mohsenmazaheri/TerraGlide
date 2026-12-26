// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/map3d/CameraRig.h"

#include "terraglide/geocore/Angles.h"

#include <algorithm>
#include <cmath>

namespace TerraGlide {

namespace {

constexpr double ChaseDistanceM = 27.0;
constexpr double ChaseElevationDeg = 13.0;
constexpr double OrbitDistanceM = 42.0;
constexpr double OrbitElevationDeg = 24.0;
constexpr double TopDownHeightM = 1400.0;
constexpr double PilotPitchDeg = -14.0;
constexpr double WingHeightM = 3.0; ///< the middle of wing and pilot, above the pilot
constexpr double FollowSeconds = 0.55;
constexpr double ZoomStep = 0.85;

/// A direction in the local frame: azimuth clockwise from north, elevation above the horizon.
Enu direction(double azimuthDeg, double elevationDeg)
{
    const double azimuth = degreesToRadians(azimuthDeg);
    const double elevation = degreesToRadians(elevationDeg);
    return {std::cos(elevation) * std::sin(azimuth), std::cos(elevation) * std::cos(azimuth), std::sin(elevation)};
}

Enu scaled(const Enu& v, double factor)
{
    return {v.east * factor, v.north * factor, v.up * factor};
}

} // namespace

void CameraRig::rotate(double yawDeg, double pitchDeg)
{
    m_yawDeg = normalizeDegrees180(m_yawDeg + yawDeg);
    m_pitchDeg = std::clamp(m_pitchDeg + pitchDeg, -60.0, 75.0);
}

void CameraRig::zoom(double steps)
{
    m_zoom = std::clamp(m_zoom * std::pow(ZoomStep, steps), 0.35, 60.0);
}

void CameraRig::resetLook()
{
    m_yawDeg = 0.0;
    m_pitchDeg = 0.0;
    m_zoom = 1.0;
}

void CameraRig::follow(double headingDeg, double seconds)
{
    const double share = 1.0 - std::exp(-std::max(seconds, 0.0) / FollowSeconds);
    m_followHeadingDeg =
        normalizeDegrees360(m_followHeadingDeg + angleDifferenceDegrees(m_followHeadingDeg, headingDeg) * share);
}

void CameraRig::snapTo(double headingDeg)
{
    m_followHeadingDeg = normalizeDegrees360(headingDeg);
}

CameraView CameraRig::view(const SimulationState& state) const
{
    constexpr Enu up{0.0, 0.0, 1.0};
    switch (state.mode) {
    case CameraMode::TopDown:
        return {{0.0, 0.0, TopDownHeightM * m_zoom}, {}, {0.0, 1.0, 0.0}};
    case CameraMode::Pilot: {
        const double azimuth = state.headingDeg + m_yawDeg;
        const double elevation = std::clamp(PilotPitchDeg + state.pitchDeg - m_pitchDeg, -89.0, 89.0);
        const double roll = degreesToRadians(state.rollDeg) * std::cos(degreesToRadians(m_yawDeg));
        const Enu right = direction(azimuth + 90.0, 0.0);
        const Enu tilted{right.east * std::sin(roll), right.north * std::sin(roll), std::cos(roll)};
        return {{}, scaled(direction(azimuth, elevation), 100.0), tilted};
    }
    case CameraMode::Orbit:
    case CameraMode::Fly: {
        const bool orbit = state.mode == CameraMode::Orbit; // orbit keeps its compass direction
        const double azimuth = (orbit ? 0.0 : m_followHeadingDeg) + m_yawDeg + 180.0;
        const double elevation =
            std::clamp((orbit ? OrbitElevationDeg : ChaseElevationDeg) + m_pitchDeg, -20.0, 88.0);
        const Enu offset = scaled(direction(azimuth, elevation), (orbit ? OrbitDistanceM : ChaseDistanceM) * m_zoom);
        return {{offset.east, offset.north, offset.up + WingHeightM}, {0.0, 0.0, WingHeightM}, up};
    }
    }
    return {{0.0, -ChaseDistanceM, 0.0}, {}, up};
}

} // namespace TerraGlide
