// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/geocore/Angles.h"
#include "terraglide/map3d/CameraRig.h"
#include "terraglide/map3d/IMapRenderer.h"

#include <QTest>
#include <QWidget>

#include <cmath>

using namespace TerraGlide;

namespace {

SimulationState flying(double heading, CameraMode mode)
{
    SimulationState state;
    state.position = {40.2, 44.5, 2000.0};
    state.headingDeg = heading;
    state.mode = mode;
    return state;
}

double length(const Enu& v)
{
    return std::sqrt(v.east * v.east + v.north * v.north + v.up * v.up);
}

} // namespace

class TestMap3d : public QObject
{
    Q_OBJECT

private slots:
    void chasesFromBehind()
    {
        CameraRig rig;
        rig.snapTo(90.0); // flying east
        const CameraView view = rig.view(flying(90.0, CameraMode::Fly));
        QVERIFY(view.eye.east < -20.0);
        QVERIFY(std::abs(view.eye.north) < 1e-6);
        QVERIFY(view.eye.up > view.target.up); // looks slightly down
    }

    void swingsBehindWithADelay()
    {
        CameraRig rig;
        rig.snapTo(350.0);
        rig.follow(10.0, 0.1); // the short way, across north
        const CameraView early = rig.view(flying(10.0, CameraMode::Fly));
        const double azimuth = radiansToDegrees(std::atan2(-early.eye.east, -early.eye.north));
        QVERIFY(azimuth > -10.0 && azimuth < 0.0);
        rig.follow(10.0, 10.0);
        const CameraView late = rig.view(flying(10.0, CameraMode::Fly));
        QVERIFY(std::abs(radiansToDegrees(std::atan2(-late.eye.east, -late.eye.north)) - 10.0) < 0.01);
    }

    void seesWhatThePilotSees()
    {
        const CameraRig rig;
        SimulationState state = flying(180.0, CameraMode::Pilot);
        const CameraView level = rig.view(state);
        QCOMPARE(length(level.eye), 0.0);
        QVERIFY(level.target.north < -50.0 && level.target.up < 0.0);
        state.rollDeg = 30.0; // right wing down while flying south: the horizon leans to the west
        QVERIFY(rig.view(state).up.east < -0.4);
    }

    void looksStraightDown()
    {
        CameraRig rig;
        rig.rotate(40.0, 20.0); // ignored from above
        const CameraView view = rig.view(flying(123.0, CameraMode::TopDown));
        QVERIFY(view.eye.up > 1000.0);
        QCOMPARE(view.eye.east, 0.0);
        QCOMPARE(view.up.north, 1.0); // north stays up
    }

    void userTurnsAndZooms()
    {
        CameraRig rig;
        const SimulationState state = flying(0.0, CameraMode::Orbit);
        const CameraView before = rig.view(state);
        rig.rotate(90.0, 0.0);
        const CameraView turned = rig.view(state);
        QVERIFY(std::abs(turned.eye.east - before.eye.north) < 1e-6);
        rig.zoom(3.0);
        QVERIFY(length(rig.view(state).eye) < length(turned.eye));
        rig.resetLook();
        QCOMPARE(rig.view(state).eye.north, before.eye.north);
        rig.zoom(-1000.0);
        QVERIFY(length(rig.view(state).eye) < 5000.0); // limited
        rig.rotate(0.0, 1000.0);
        QVERIFY(rig.view(state).eye.up > 0.0);
    }

    void placeholderKnowsNoGround()
    {
        QWidget parent;
        IMapRenderer* renderer = createMapRenderer(&parent);
        QCOMPARE(renderer->backendName(), QStringLiteral("placeholder")); // forced by TG_RENDERER
        QCOMPARE(renderer->widget()->parentWidget(), &parent);
        QVERIFY(!renderer->groundHeight({40.2, 44.5, 0.0}));
        renderer->setState(flying(0.0, CameraMode::Fly));
        renderer->setLabelLanguage(QStringLiteral("hy"));
    }
};

QTEST_MAIN(TestMap3d)
#include "tst_map3d.moc"
