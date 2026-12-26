// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoBounds.h"
#include "terraglide/sim/ParagliderModel.h"
#include "terraglide/sim/SimulationClock.h"
#include "terraglide/sim/SimulationState.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <functional>
#include <optional>

namespace TerraGlide {

/// Runs the paraglider: takes the controls, advances the model in fixed steps, holds or changes the
/// height, keeps the glider above the ground and the roofs and inside the map, and publishes every new
/// SimulationState.
class FlightController : public QObject
{
    Q_OBJECT

public:
    /// Ground height (WGS84 ellipsoid) under a point, or nullopt while the terrain is not loaded.
    using GroundHeight = std::function<std::optional<double>(const GeoPoint&)>;

    static constexpr double MinimumClearanceM = 20.0;
    static constexpr double MaximumAltitudeM = 8000.0;
    static constexpr double MinimumTimeScale = 1.0;
    static constexpr double MaximumTimeScale = 30.0;

    explicit FlightController(QObject* parent = nullptr);

    [[nodiscard]] const SimulationState& state() const { return m_state; }
    [[nodiscard]] const FlightControls& controls() const { return m_controls; }
    [[nodiscard]] const Wind& wind() const { return m_wind; }
    [[nodiscard]] double timeScale() const { return m_timeScale; }

    void setControls(const FlightControls& controls) { m_controls = controls; }
    void setWind(const Wind& wind) { m_wind = wind; }
    void setTimeScale(double scale);
    void setGroundHeight(GroundHeight provider) { m_groundHeight = std::move(provider); }
    /// Top of the building at a point, or nullopt where there is none. The glider climbs over them.
    void setRoofHeight(GroundHeight provider) { m_roofHeight = std::move(provider); }

    /// Flies to a height above the ground here and holds it (as an altitude, not along every hill). The
    /// stick and the climb control set a new one. While the ground is unknown it counts from the ellipsoid.
    void setTargetHeight(double metres);
    /// The height being held, above the ground under the glider now.
    [[nodiscard]] double targetHeight() const;
    void setBounds(const std::optional<GeoBounds>& bounds) { m_bounds = bounds; }

    /// Puts the glider at a place, wings level. Returns false for an invalid position.
    bool placeAt(const GeoPoint& position, double headingDeg);
    void setCameraMode(CameraMode mode);
    void setPaused(bool paused);

    /// Starts the real-time loop; without it (tests) call advance() yourself.
    void start();
    void stop();
    /// Simulates `elapsed` seconds of real time (times the time scale).
    void advance(SimulationClock::Seconds elapsed);

signals:
    void stateChanged(const TerraGlide::SimulationState& state);

private:
    void keepInsideTheWorld();
    [[nodiscard]] double heightCorrection() const;
    [[nodiscard]] double obstacleClimb() const;

    SimulationState m_state;
    FlightControls m_controls;
    Wind m_wind;
    double m_timeScale = 1.0;
    std::optional<GeoBounds> m_bounds;
    GroundHeight m_groundHeight;
    GroundHeight m_roofHeight;
    double m_targetAltitudeM = 0.0;
    ParagliderModel m_model;
    SimulationClock m_clock{SimulationClock::Seconds(1.0 / 240.0), 24}; // fine enough to look smooth at any frame rate
    QTimer m_timer;
    QElapsedTimer m_elapsed;
};

} // namespace TerraGlide
