// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/sim/FlightController.h"

#include "terraglide/geocore/Angles.h"
#include "terraglide/geocore/LocalFrame.h"

#include <algorithm>
#include <cmath>

namespace TerraGlide {

namespace {
constexpr int FrameIntervalMs = 16;
constexpr double LongestStep = 0.25;      // seconds between two looks at the height, also when time runs fast
constexpr double HoldGain = 0.6;          // climb per metre of error
constexpr double HoldMps = 40.0;          // fastest climb or descent to a target height
constexpr double CoastSeconds = 0.8;      // how long the glider still climbs after the pilot lets go
constexpr double ObstacleMps = 30.0;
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
    m_targetAltitudeM = m_state.position.altitudeM;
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
    const double seconds = steps * m_clock.step().count() * m_timeScale;
    const int parts = static_cast<int>(std::ceil(seconds / LongestStep));
    for (int i = 0; i < parts; ++i) {
        m_model.step(m_state, m_controls, m_wind, seconds / parts, heightCorrection());
        keepInsideTheWorld();
        if (ParagliderModel::requestedClimbMps(m_controls) != 0.0) // the pilot chooses the height to hold
            m_targetAltitudeM = m_state.position.altitudeM + m_state.verticalSpeedMps * CoastSeconds;
    }
    emit stateChanged(m_state);
}

void FlightController::setTargetHeight(double metres)
{
    const double ground = m_state.heightAboveGroundM ? m_state.position.altitudeM - *m_state.heightAboveGroundM : 0.0;
    m_targetAltitudeM = std::min(ground + std::max(metres, MinimumClearanceM), MaximumAltitudeM);
}

double FlightController::targetHeight() const
{
    const double ground = m_state.heightAboveGroundM ? m_state.position.altitudeM - *m_state.heightAboveGroundM : 0.0;
    return std::max(m_targetAltitudeM - ground, MinimumClearanceM);
}

double FlightController::heightCorrection() const
{
    const double pilot = ParagliderModel::requestedClimbMps(m_controls);
    const double hold = pilot != 0.0 ? 0.0
                                     : std::clamp((m_targetAltitudeM - m_state.position.altitudeM) * HoldGain, -HoldMps, HoldMps);
    return std::max(hold, obstacleClimb() - pilot);
}

/// The climb rate that clears hills and buildings on the way; negative when there is room to descend.
double FlightController::obstacleClimb() const
{
    const LocalFrame frame(m_state.position);
    const double heading = degreesToRadians(m_state.headingDeg);
    double needed = -1000.0;
    for (const double seconds : {0.0, 1.5, 3.0, 4.5, 6.0}) {
        const double way = std::max(m_state.speedMps, ParagliderModel::MinimumAirspeedMps) * seconds;
        const GeoPoint there = frame.toGeo({way * std::sin(heading), way * std::cos(heading), 0.0});
        for (const GroundHeight* provider : {&m_groundHeight, &m_roofHeight}) {
            if (const auto top = *provider ? (*provider)(there) : std::nullopt)
                needed = std::max(needed, (*top + MinimumClearanceM - m_state.position.altitudeM) / std::max(seconds, 0.8));
        }
    }
    return std::min(needed, ObstacleMps);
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
