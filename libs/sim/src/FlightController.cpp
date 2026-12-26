// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/sim/FlightController.h"

#include "terraglide/geocore/Angles.h"

#include <algorithm>
#include <cmath>

namespace TerraGlide {

namespace {
constexpr int FrameIntervalMs = 16;
} // namespace

FlightController::FlightController(QObject* parent) : QObject(parent)
{
    m_timer.setInterval(FrameIntervalMs);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this,
            [this] { advance(SimulationClock::Seconds(static_cast<double>(m_elapsed.nsecsElapsed()) * 1e-9)); });
}

void FlightController::setTimeScale(double scale)
{
    m_timeScale = std::clamp(scale, MinimumTimeScale, MaximumTimeScale);
}

bool FlightController::placeAt(const GeoPoint& position, double headingDeg)
{
    if (!position.isValid() || !std::isfinite(position.altitudeM))
        return false;
    m_state.position = position;
    m_state.headingDeg = normalizeDegrees360(headingDeg);
    m_state.pitchDeg = 0.0;
    m_state.rollDeg = 0.0;
    m_state.verticalSpeedMps = 0.0;
    m_state.speedMps = 0.0;
    m_clock.reset();
    keepInsideTheWorld();
    emit stateChanged(m_state);
    return true;
}

void FlightController::setCameraMode(CameraMode mode)
{
    if (m_state.mode == mode)
        return;
    m_state.mode = mode;
    emit stateChanged(m_state);
}

void FlightController::setPaused(bool paused)
{
    if (m_state.paused == paused)
        return;
    m_state.paused = paused;
    m_clock.reset();
    emit stateChanged(m_state);
}

void FlightController::start()
{
    m_elapsed.start();
    m_timer.start();
}

void FlightController::stop()
{
    m_timer.stop();
}

void FlightController::advance(SimulationClock::Seconds elapsed)
{
    m_elapsed.restart();
    if (m_state.paused)
        return;
    const int steps = m_clock.advance(elapsed);
    if (steps == 0)
        return;
    m_model.step(m_state, m_controls, m_wind, steps * m_clock.step().count() * m_timeScale);
    keepInsideTheWorld();
    emit stateChanged(m_state);
}

void FlightController::keepInsideTheWorld()
{
    m_state.atMapEdge = false;
    if (m_bounds && !m_bounds->contains(m_state.position)) {
        m_state.position = m_bounds->clamped(m_state.position);
        m_state.atMapEdge = true;
    }

    const std::optional<double> ground = m_groundHeight ? m_groundHeight(m_state.position) : std::nullopt;
    const double lowest = ground ? *ground + MinimumClearanceM : -400.0;
    if (m_state.position.altitudeM < lowest) {
        m_state.position.altitudeM = lowest;
        m_state.verticalSpeedMps = std::max(m_state.verticalSpeedMps, 0.0);
    } else if (m_state.position.altitudeM > MaximumAltitudeM) {
        m_state.position.altitudeM = MaximumAltitudeM;
        m_state.verticalSpeedMps = std::min(m_state.verticalSpeedMps, 0.0);
    }
    m_state.heightAboveGroundM = ground ? std::optional(m_state.position.altitudeM - *ground) : std::nullopt;
}

} // namespace TerraGlide
