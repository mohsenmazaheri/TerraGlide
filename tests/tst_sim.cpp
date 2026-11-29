// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/sim/ManualPositionSource.h"
#include "terraglide/sim/SimulationClock.h"

#include <QSignalSpy>
#include <QTest>

#include <cmath>
#include <limits>
#include <stdexcept>

using namespace TerraGlide;
using Seconds = SimulationClock::Seconds;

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

    void publishesValidPositions()
    {
        ManualPositionSource source;
        QVERIFY(!source.hasPosition());
        QSignalSpy spy(&source, &IPositionSource::positionChanged);

        const GeoPoint tehran{35.6997, 51.3380, 2500.0};
        QVERIFY(source.setPosition(tehran));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().value<GeoPoint>(), tehran);
        QVERIFY(source.hasPosition());
        QCOMPARE(source.lastPosition(), tehran);
    }

    void rejectsInvalidPositions()
    {
        ManualPositionSource source;
        const GeoPoint tehran{35.6997, 51.3380, 2500.0};
        source.setPosition(tehran);
        QSignalSpy spy(&source, &IPositionSource::positionChanged);

        QVERIFY(!source.setPosition({95.0, 51.0, 0.0}));
        QVERIFY(!source.setPosition({35.0, 200.0, 0.0}));
        QVERIFY(!source.setPosition({35.0, 51.0, std::numeric_limits<double>::infinity()}));
        QCOMPARE(spy.count(), 0);
        QCOMPARE(source.lastPosition(), tehran);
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
