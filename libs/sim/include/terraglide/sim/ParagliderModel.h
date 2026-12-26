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
    double climb = 0.0;         ///< motor: +1 = climb, -1 = descend, 0 = keep the height

    friend constexpr bool operator==(const FlightControls&, const FlightControls&) = default;
};

struct Wind
{
    double speedMps = 0.0;
    double fromDeg = 0.0; ///< the direction the wind comes from, as in weather reports

    friend constexpr bool operator==(const Wind&, const Wind&) = default;
};

/// A simple motorised paraglider: it always moves forward through the air, turns by banking (coordinated
/// turn), drifts with the wind and keeps its height until the pilot climbs or descends. Meant to feel
/// right in a simulator, not to replace an aerodynamic model. No Qt objects, no clock, no terrain.
class ParagliderModel
{
public:
    static constexpr double MinimumAirspeedMps = 6.0;
    static constexpr double MaximumAirspeedMps = 25.0;
    static constexpr double MaximumBankDeg = 45.0;
    static constexpr double ClimbMps = 9.0; ///< with FlightControls::climb at 1

    /// Advances `state` by `seconds` (split into short sub-steps, so long steps stay stable).
    /// `correctionMps` is climb added by an autopilot.
    void step(SimulationState& state, const FlightControls& controls, const Wind& wind, double seconds,
              double correctionMps = 0.0) const;

    /// The climb rate the pilot asks for with the motor and the stick.
    [[nodiscard]] static double requestedClimbMps(const FlightControls& controls);
    /// Trim speed changed by pulling back or pushing forward, within the wing's limits.
    [[nodiscard]] static double effectiveAirspeedMps(const FlightControls& controls);

private:
    static void subStep(SimulationState& state, const FlightControls& controls, const Wind& wind, double seconds,
                        double correctionMps);
};

} // namespace TerraGlide
