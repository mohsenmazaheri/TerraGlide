// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/sim/ParagliderModel.h"

#include "terraglide/geocore/Angles.h"
#include "terraglide/geocore/LocalFrame.h"

#include <algorithm>
#include <cmath>

namespace TerraGlide {

namespace {

constexpr double Gravity = 9.80665;
constexpr double LongestSubStep = 0.05;
constexpr double RollTimeConstant = 0.7;     // seconds to roll most of the way into a turn
constexpr double PitchTimeConstant = 0.5;
constexpr double VerticalTimeConstant = 0.8;
constexpr double MaximumPitchDeg = 14.0;
constexpr double PitchSpeedShare = 0.35;     // full stick changes the airspeed by 35 %
constexpr double DiveMps = 6.0;              // sink with the stick fully forward
constexpr double PullMps = 5.0;              // climb with the stick fully back

/// Moves `value` towards `target` as a first-order lag.
double approach(double value, double target, double timeConstant, double dt)
{
    return target + (value - target) * std::exp(-dt / timeConstant);
}

} // namespace

double ParagliderModel::requestedClimbMps(const FlightControls& controls)
{
    const double pitch = std::clamp(controls.pitch, -1.0, 1.0);
    return std::clamp(controls.climb, -1.0, 1.0) * ClimbMps - (pitch >= 0.0 ? DiveMps : PullMps) * pitch;
}

double ParagliderModel::effectiveAirspeedMps(const FlightControls& controls)
{
    const double pitch = std::clamp(controls.pitch, -1.0, 1.0);
    return std::clamp(controls.airspeedMps * (1.0 + PitchSpeedShare * pitch), MinimumAirspeedMps, MaximumAirspeedMps);
}

void ParagliderModel::step(SimulationState& state, const FlightControls& controls, const Wind& wind,
                           double seconds, double correctionMps) const
{
    if (!(seconds > 0.0))
        return;
    const int count = static_cast<int>(std::ceil(seconds / LongestSubStep));
    for (int i = 0; i < count; ++i)
        subStep(state, controls, wind, seconds / count, correctionMps);
}

void ParagliderModel::subStep(SimulationState& state, const FlightControls& controls, const Wind& wind, double dt,
                              double correctionMps)
{
    const double turn = std::clamp(controls.turn, -1.0, 1.0);
    const double pitch = std::clamp(controls.pitch, -1.0, 1.0);
    const double airspeed = effectiveAirspeedMps(controls);

    state.rollDeg = approach(state.rollDeg, turn * MaximumBankDeg, RollTimeConstant, dt);
    state.pitchDeg = approach(state.pitchDeg, -pitch * MaximumPitchDeg, PitchTimeConstant, dt);

    // Coordinated turn: the bank angle and the airspeed decide how fast the heading changes.
    const double turnRate = Gravity * std::tan(degreesToRadians(state.rollDeg)) / airspeed;
    state.headingDeg = normalizeDegrees360(state.headingDeg + radiansToDegrees(turnRate) * dt);

    state.verticalSpeedMps = approach(state.verticalSpeedMps, requestedClimbMps(controls) + correctionMps, VerticalTimeConstant, dt);

    const double heading = degreesToRadians(state.headingDeg);
    const double windTo = degreesToRadians(wind.fromDeg + 180.0);
    const double east = airspeed * std::sin(heading) + wind.speedMps * std::sin(windTo);
    const double north = airspeed * std::cos(heading) + wind.speedMps * std::cos(windTo);
    state.speedMps = std::hypot(east, north);
    state.position = LocalFrame(state.position).toGeo({east * dt, north * dt, state.verticalSpeedMps * dt});
}

} // namespace TerraGlide
