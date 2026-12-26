// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/sim/SimulationState.h"

namespace TerraGlide {

/// What the pilot does. The joystick (or the arrow keys) sets turn and pitch, sliders set the rest.
struct FlightControls
{
    double turn = 0.0;          ///< -1 = hard left, +1 = hard right
    double pitch = 0.0;         ///< -1 = pull back (slower, climbs), +1 = push forward (faster, dives)
    double airspeedMps = 11.0;  ///< trim speed through the air
    double liftMps = 1.1;       ///< rising air or motor thrust; about 1.1 keeps the height at trim speed

    friend constexpr bool operator==(const FlightControls&, const FlightControls&) = default;
};

struct Wind
{
    double speedMps = 0.0;
    double fromDeg = 0.0; ///< the direction the wind comes from, as in weather reports

    friend constexpr bool operator==(const Wind&, const Wind&) = default;
};

/// A simple paraglider: it always moves forward through the air, turns by banking (coordinated turn),
/// sinks more the faster it flies and the steeper it banks, and drifts with the wind. Meant to feel
/// right in a simulator, not to replace an aerodynamic model. No Qt objects, no clock, no terrain.
class ParagliderModel
{
public:
    static constexpr double MinimumAirspeedMps = 6.0;
    static constexpr double MaximumAirspeedMps = 25.0;
    static constexpr double MaximumBankDeg = 45.0;

    /// Advances `state` by `seconds` (split into short sub-steps, so long steps stay stable).
    void step(SimulationState& state, const FlightControls& controls, const Wind& wind, double seconds) const;

    /// Sink rate in still air, positive downwards.
    [[nodiscard]] static double sinkRateMps(double airspeedMps, double bankDeg);
    /// Trim speed changed by pulling back or pushing forward, within the wing's limits.
    [[nodiscard]] static double effectiveAirspeedMps(const FlightControls& controls);

private:
    static void subStep(SimulationState& state, const FlightControls& controls, const Wind& wind, double seconds);
};

} // namespace TerraGlide
