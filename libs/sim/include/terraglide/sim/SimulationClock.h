// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <chrono>

namespace TerraGlide {

/// Fixed-step simulation clock: the flight model always advances by the same step (default 1/120 s),
/// independent of the frame rate. Feed it the real elapsed time per frame; it says how many steps to
/// run and how far the leftover time is into the next step (for interpolation).
class SimulationClock
{
public:
    using Seconds = std::chrono::duration<double>;

    explicit SimulationClock(Seconds step = Seconds(1.0 / 120.0), int maxStepsPerFrame = 12);

    /// Adds elapsed real time and returns the number of fixed steps to simulate now. When a frame
    /// takes very long (debugger, window drag), at most maxStepsPerFrame run and the rest is dropped.
    int advance(Seconds elapsed);

    [[nodiscard]] Seconds step() const { return m_step; }

    /// Leftover time as a fraction of a step, in [0, 1).
    [[nodiscard]] double alpha() const { return m_accumulated / m_step; }

    void reset() { m_accumulated = Seconds::zero(); }

private:
    Seconds m_step;
    int m_maxSteps;
    Seconds m_accumulated{0.0};
};

} // namespace TerraGlide
