// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/geocore/Angles.h"
#include "terraglide/geocore/Geodesy.h"
#include "terraglide/geocore/LocalFrame.h"
#include "terraglide/sim/FlightController.h"
#include "terraglide/sim/SimulationClock.h"

#include <QSignalSpy>
#include <QTest>

#include <cmath>
#include <limits>
#include <stdexcept>

using namespace TerraGlide;
using Seconds = SimulationClock::Seconds;

namespace {

const GeoPoint Home{35.7, 51.4, 2000.0};

SimulationState start(double heading)
{
    SimulationState state;
    state.position = Home;
    state.headingDeg = heading;
    return state;
}

} // namespace

class TestSim : public QObject
{
    Q_OBJECT

private slots:
    void runsFixedSteps()
    {
        SimulationClock clock(Seconds(0.01));
        QCOMPARE(clock.advance(Seconds(0.025)), 2);
        QVERIFY(std::abs(clock.alpha() - 0.5) < 1e-9);
        QCOMPARE(clock.advance(Seconds(0.005)), 1); // leftover 0.005 + 0.005
        QVERIFY(clock.alpha() < 1e-9);
    }

    void accumulatesShortFrames()
    {
        SimulationClock clock(Seconds(0.01));
        QCOMPARE(clock.advance(Seconds(0.004)), 0);
        QCOMPARE(clock.advance(Seconds(0.004)), 0);
        QCOMPARE(clock.advance(Seconds(0.004)), 1);
    }

    void dropsBacklogAfterLongFrames()
    {
        SimulationClock clock(Seconds(0.01), 5);
        QCOMPARE(clock.advance(Seconds(1.0)), 5);
        QVERIFY(clock.alpha() < 1.0);
        QCOMPARE(clock.advance(Seconds(0.0)), 0);
    }

    void ignoresNegativeTime()
    {
        SimulationClock clock(Seconds(0.01));
        QCOMPARE(clock.advance(Seconds(-1.0)), 0);
        QCOMPARE(clock.alpha(), 0.0);
    }

    void resets()
    {
        SimulationClock clock(Seconds(0.01));
        clock.advance(Seconds(0.005));
        clock.reset();
        QCOMPARE(clock.alpha(), 0.0);
    }

    void rejectsInvalidSettings()
    {
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, SimulationClock(Seconds(0.0)));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, SimulationClock(Seconds(0.01), 0));
    }

    // --- ParagliderModel ---------------------------------------------------------------------------

    void fliesStraightAtTrimSpeed()
    {
        SimulationState state = start(90.0);
        ParagliderModel().step(state, {}, {}, 60.0);
        const Enu moved = LocalFrame(Home).toEnu(state.position);
        QVERIFY2(std::abs(moved.east - 660.0) < 1.0, qPrintable(QString::number(moved.east))); // 11 m/s for a minute
        QVERIFY(std::abs(moved.north) < 1.0);
        QVERIFY(std::abs(state.position.altitudeM - Home.altitudeM) < 0.5); // nobody touched the height
        QCOMPARE(state.headingDeg, 90.0);
        QVERIFY(std::abs(state.speedMps - 11.0) < 1e-6);
    }

    void turnsWithTheStick()
    {
        for (const double turn : {0.5, -0.5}) {
            SimulationState state = start(0.0);
            FlightControls controls;
            controls.turn = turn;
            ParagliderModel().step(state, controls, {}, 4.0);
            QVERIFY(angleDifferenceDegrees(0.0, state.headingDeg) * turn > 5.0); // right stick = clockwise
            QVERIFY(state.rollDeg * turn > 5.0);
        }
    }

    void divesForwardAndClimbsBack()
    {
        SimulationState dive = start(0.0);
        SimulationState climb = start(0.0);
        FlightControls controls;
        controls.pitch = 1.0;
        ParagliderModel().step(dive, controls, {}, 5.0);
        const double fast = ParagliderModel::effectiveAirspeedMps(controls);
        controls.pitch = -1.0;
        ParagliderModel().step(climb, controls, {}, 5.0);
        QVERIFY(dive.position.altitudeM < Home.altitudeM - 10.0 && dive.verticalSpeedMps < 0.0 && dive.pitchDeg < 0.0);
        QVERIFY(climb.position.altitudeM > Home.altitudeM + 5.0 && climb.verticalSpeedMps > 0.0);
        QVERIFY(fast > ParagliderModel::effectiveAirspeedMps(controls));
    }

    void climbsAndDescendsWithTheMotor()
    {
        SimulationState state = start(0.0);
        FlightControls controls;
        controls.climb = 1.0;
        ParagliderModel().step(state, controls, {}, 10.0);
        QVERIFY(state.position.altitudeM > Home.altitudeM + 70.0);
        controls.climb = -1.0;
        ParagliderModel().step(state, controls, {}, 20.0);
        QVERIFY(state.position.altitudeM < Home.altitudeM - 60.0);
        controls.climb = 5.0; // out of range
        QCOMPARE(ParagliderModel::requestedClimbMps(controls), ParagliderModel::ClimbMps);
    }

    void driftsWithTheWind()
    {
        SimulationState state = start(0.0);
        ParagliderModel().step(state, {}, Wind{5.0, 270.0}, 20.0); // a west wind blows towards the east
        const Enu moved = LocalFrame(Home).toEnu(state.position);
        QVERIFY(std::abs(moved.east - 100.0) < 1.0);
        QVERIFY(std::abs(moved.north - 220.0) < 1.0);
    }

    void limitsTheAirspeed()
    {
        FlightControls controls;
        controls.airspeedMps = 100.0;
        QCOMPARE(ParagliderModel::effectiveAirspeedMps(controls), ParagliderModel::MaximumAirspeedMps);
        controls.airspeedMps = 0.0;
        QCOMPARE(ParagliderModel::effectiveAirspeedMps(controls), ParagliderModel::MinimumAirspeedMps);
    }

    void staysStableInLongSteps()
    {
        SimulationState one = start(30.0);
        SimulationState many = one;
        FlightControls controls;
        controls.turn = 0.4;
        ParagliderModel().step(one, controls, {}, 2.0);
        for (int i = 0; i < 40; ++i)
            ParagliderModel().step(many, controls, {}, 0.05);
        QVERIFY(Wgs84::chordDistanceM(one.position, many.position) < 0.01);
        const SimulationState before = one;
        ParagliderModel().step(one, controls, {}, 0.0);
        QCOMPARE(one, before);
    }

    // --- FlightController --------------------------------------------------------------------------

    void placesTheGlider()
    {
        FlightController controller;
        QSignalSpy spy(&controller, &FlightController::stateChanged);
        QVERIFY(controller.placeAt(Home, 370.0));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.state().position, Home);
        QCOMPARE(controller.state().headingDeg, 10.0);
        QVERIFY(!controller.placeAt({95.0, 51.0, 0.0}, 0.0));
        QVERIFY(!controller.placeAt({35.0, 51.0, std::numeric_limits<double>::infinity()}, 0.0));
        QCOMPARE(controller.state().position, Home);
    }

    void advancesAndPauses()
    {
        FlightController controller;
        controller.placeAt(Home, 0.0);
        controller.advance(Seconds(0.05));
        const GeoPoint after = controller.state().position;
        QVERIFY(after.latitudeDeg > Home.latitudeDeg);
        controller.setPaused(true);
        controller.advance(Seconds(0.05));
        QCOMPARE(controller.state().position, after);
        QVERIFY(controller.state().paused);
    }

    void runsFasterWithTheTimeScale()
    {
        const auto distance = [](double scale) {
            FlightController controller;
            controller.placeAt(Home, 0.0);
            controller.setTimeScale(scale);
            for (int i = 0; i < 20; ++i)
                controller.advance(Seconds(0.05));
            return Wgs84::chordDistanceM(Home, controller.state().position);
        };
        QVERIFY(std::abs(distance(10.0) / distance(1.0) - 10.0) < 0.1);
        FlightController controller;
        controller.setTimeScale(1000.0);
        QCOMPARE(controller.timeScale(), FlightController::MaximumTimeScale);
    }

    void staysAboveTheGround()
    {
        FlightController controller;
        controller.setGroundHeight([](const GeoPoint&) { return std::optional(1000.0); });
        controller.placeAt({35.7, 51.4, 900.0}, 0.0); // below the ground
        QCOMPARE(controller.state().position.altitudeM, 1000.0 + FlightController::MinimumClearanceM);
        QCOMPARE(controller.state().heightAboveGroundM, std::optional(FlightController::MinimumClearanceM));
        FlightControls dive;
        dive.pitch = 1.0;
        controller.setControls(dive);
        for (int i = 0; i < 40; ++i)
            controller.advance(Seconds(0.1));
        QVERIFY(controller.state().position.altitudeM >= 1000.0 + FlightController::MinimumClearanceM);
        QVERIFY(controller.state().verticalSpeedMps > -0.5);
        controller.setGroundHeight([](const GeoPoint&) { return std::nullopt; });
        controller.advance(Seconds(0.1));
        QVERIFY(!controller.state().heightAboveGroundM);
    }

    void fliesToTheChosenHeight()
    {
        FlightController controller;
        controller.setGroundHeight([](const GeoPoint&) { return std::optional(1000.0); });
        controller.placeAt({35.7, 51.4, 1300.0}, 0.0);
        QCOMPARE(controller.targetHeight(), 300.0);
        const auto fly = [&](double seconds) {
            for (double t = 0.0; t < seconds; t += 0.05)
                controller.advance(Seconds(0.05));
        };
        fly(20.0);
        QVERIFY(std::abs(*controller.state().heightAboveGroundM - 300.0) < 0.5); // keeps its height by itself
        controller.setTargetHeight(700.0);
        fly(30.0);
        QVERIFY2(std::abs(*controller.state().heightAboveGroundM - 700.0) < 2.0,
                 qPrintable(QString::number(*controller.state().heightAboveGroundM)));
        controller.setTargetHeight(1.0);
        fly(40.0);
        QVERIFY(*controller.state().heightAboveGroundM >= FlightController::MinimumClearanceM);
        QVERIFY(*controller.state().heightAboveGroundM < FlightController::MinimumClearanceM + 3.0);

        // The pilot climbs and lets go: the glider stays where it is then.
        FlightControls up;
        up.climb = 1.0;
        controller.setControls(up);
        fly(10.0);
        controller.setControls({});
        const double height = *controller.state().heightAboveGroundM;
        QVERIFY(height > 80.0);
        fly(20.0);
        QVERIFY2(std::abs(*controller.state().heightAboveGroundM - height) < 15.0,
                 qPrintable(QString::number(*controller.state().heightAboveGroundM - height)));

        controller.setTimeScale(FlightController::MaximumTimeScale); // must not swing when time runs fast
        controller.setTargetHeight(500.0);
        fly(10.0);
        QVERIFY(std::abs(*controller.state().heightAboveGroundM - 500.0) < 2.0);
    }

    void climbsOverBuildings()
    {
        // A block of 100 m height and 200 m depth, some way ahead.
        const LocalFrame frame({35.7, 51.4, 0.0});
        FlightController controller;
        controller.setGroundHeight([](const GeoPoint&) { return std::optional(1000.0); });
        controller.setRoofHeight([&frame](const GeoPoint& point) {
            const double north = frame.toEnu(point).north;
            return north > 200.0 && north < 400.0 ? std::optional(1100.0) : std::nullopt;
        });
        controller.placeAt({35.7, 51.4, 1040.0}, 0.0);
        for (int i = 0; i < 1200; ++i) {
            controller.advance(Seconds(0.05));
            const double north = frame.toEnu(controller.state().position).north;
            if (north > 200.0 && north < 400.0)
                QVERIFY2(controller.state().position.altitudeM > 1100.0, qPrintable(QString::number(north)));
        }
        QVERIFY(std::abs(*controller.state().heightAboveGroundM - 40.0) < 2.0); // and back to the chosen height
    }

    void staysOnTheMap()
    {
        FlightController controller;
        controller.setBounds(GeoBounds{51.3, 35.6, 51.5, 35.8});
        controller.placeAt({35.7999, 51.4, 2000.0}, 0.0);
        QVERIFY(!controller.state().atMapEdge);
        controller.setTimeScale(30.0);
        for (int i = 0; i < 20; ++i)
            controller.advance(Seconds(0.1));
        QCOMPARE(controller.state().position.latitudeDeg, 35.8);
        QVERIFY(controller.state().atMapEdge);
    }

    void runsInRealTime()
    {
        FlightController controller;
        controller.placeAt(Home, 0.0);
        QSignalSpy spy(&controller, &FlightController::stateChanged);
        controller.start();
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() > 5, 2000);
        controller.stop();
        QVERIFY(controller.state().position.latitudeDeg > Home.latitudeDeg);
    }

    void switchesCameras()
    {
        FlightController controller;
        QSignalSpy spy(&controller, &FlightController::stateChanged);
        controller.setCameraMode(CameraMode::Pilot);
        controller.setCameraMode(CameraMode::Pilot);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(controller.state().mode, CameraMode::Pilot);
    }

    void comparesStates()
    {
        SimulationState a;
        SimulationState b;
        QVERIFY(a == b);
        b.headingDeg = 90.0;
        QVERIFY(!(a == b));
    }
};

QTEST_GUILESS_MAIN(TestSim)
#include "tst_sim.moc"
