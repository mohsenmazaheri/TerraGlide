// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/sim/SimulationClock.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace TerraGlide {

SimulationClock::SimulationClock(Seconds step, int maxStepsPerFrame) : m_step(step), m_maxSteps(maxStepsPerFrame)
{
    if (step <= Seconds::zero() || maxStepsPerFrame < 1)
        throw std::invalid_argument("SimulationClock: step must be positive and maxStepsPerFrame >= 1");
}

int SimulationClock::advance(Seconds elapsed)
{
    m_accumulated += std::max(elapsed, Seconds::zero());
    int steps = 0;
    while (m_accumulated >= m_step && steps < m_maxSteps) {
        m_accumulated -= m_step;
        ++steps;
    }
    if (steps == m_maxSteps && m_accumulated >= m_step) // spiral-of-death guard: drop the backlog
        m_accumulated = Seconds(std::fmod(m_accumulated.count(), m_step.count()));
    return steps;
}

} // namespace TerraGlide
