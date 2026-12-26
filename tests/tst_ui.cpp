// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/geocore/Geodesy.h"
#include "terraglide/i18n/LanguageManager.h"
#include "terraglide/map2d/IMap2DView.h"
#include "terraglide/map3d/IMapRenderer.h"
#include "terraglide/ui/FlightControlPanel.h"
#include "terraglide/ui/FlightHud.h"
#include "terraglide/ui/JoystickWidget.h"
#include "terraglide/ui/KeyboardPilot.h"
#include "terraglide/ui/MapSimWidget.h"
#include "terraglide/ui/Theme.h"

#include <QApplication>
#include <QFontDatabase>
#include <QFontInfo>
#include <QPushButton>
#include <QSignalSpy>
#include <QSlider>
#include <QTest>

#include <cmath>

using namespace TerraGlide;

namespace {

DataCatalog testCatalog()
{
    const QByteArray json = R"({"version": 1, "name": "Tehran", "bounds": [51.15, 35.55, 51.65, 35.95],
        "home": {"lat": 35.7, "lon": 51.4, "alt": 2500, "heading": 30},
        "layers": [{"id": "dem", "kind": "elevation", "path": "missing/dem.tif"}]})";
    return *DataCatalog::fromJson(json, QDir::current());
}

} // namespace

class TestUi : public QObject
{
    Q_OBJECT

private slots:
    // --- joystick ----------------------------------------------------------------------------------

    void joystickFollowsTheMouseAndSpringsBack()
    {
        JoystickWidget stick;
        stick.resize(200, 200);
        QSignalSpy spy(&stick, &JoystickWidget::valueChanged);
        QTest::mousePress(&stick, Qt::LeftButton, {}, {100, 100});
        QTest::mouseMove(&stick, {130, 60}); // right and up = turn right and push forward
        QVERIFY(stick.value().x() > 0.3 && stick.value().y() > 0.3);
        QVERIFY(stick.isHeld());
        QTest::mouseMove(&stick, {400, 100}); // far outside: full deflection, not more
        QVERIFY(std::abs(stick.value().x() - 1.0) < 1e-9);
        QTest::mouseRelease(&stick, Qt::LeftButton, {}, {400, 100});
        QTRY_COMPARE_WITH_TIMEOUT(stick.value(), QPointF(0, 0), 2000);
        QVERIFY(spy.count() > 3);
    }

    void joystickStaysInTheCircle()
    {
        JoystickWidget stick;
        stick.setValue({1.0, 1.0});
        QVERIFY(std::abs(std::hypot(stick.value().x(), stick.value().y()) - 1.0) < 1e-9);
    }

    void joystickIsNotMirrored()
    {
        JoystickWidget stick;
        stick.setLayoutDirection(Qt::RightToLeft);
        stick.resize(200, 200);
        QTest::mousePress(&stick, Qt::LeftButton, {}, {40, 100});
        QVERIFY(stick.value().x() < 0.0); // left is left in Persian too
    }

    // --- control panel -----------------------------------------------------------------------------

    void slidersFlyTheGlider()
    {
        FlightController controller;
        FlightControlPanel panel(controller);
        panel.speedSlider()->setValue(72);
        panel.windSpeedSlider()->setValue(18);
        panel.windDirectionSlider()->setValue(270);
        panel.timeSlider()->setValue(5);
        panel.joystick()->setValue({-0.5, 0.25});
        QCOMPARE(controller.controls().airspeedMps, 20.0);
        QCOMPARE(controller.controls().turn, -0.5);
        QCOMPARE(controller.controls().pitch, 0.25);
        QCOMPARE(controller.wind(), Wind({5.0, 270.0}));
        QCOMPARE(controller.timeScale(), 5.0);
        panel.resetControls();
        QCOMPARE(controller.timeScale(), 1.0);
        QCOMPARE(controller.wind().speedMps, 0.0);
    }

    void changesTheHeight()
    {
        FlightController controller;
        controller.setGroundHeight([](const GeoPoint&) { return std::optional(1000.0); });
        FlightControlPanel panel(controller);
        controller.placeAt({35.7, 51.4, 1400.0}, 0.0);
        QCOMPARE(panel.heightSlider()->value(), FlightControlPanel::sliderValueFor(400.0)); // follows the glider

        panel.heightSlider()->setValue(FlightControlPanel::sliderValueFor(800.0));
        QVERIFY(std::abs(controller.targetHeight() - 800.0) < 5.0);
        controller.advance(SimulationClock::Seconds(0.05));
        QCOMPARE(panel.heightSlider()->value(), FlightControlPanel::sliderValueFor(800.0)); // stays while it climbs
        QVERIFY(controller.state().verticalSpeedMps > 0.0);

        for (const auto& [button, climb] : {std::pair{panel.climbButton(), 1.0}, {panel.descendButton(), -1.0}}) {
            QTest::mousePress(button, Qt::LeftButton);
            QCOMPARE(controller.controls().climb, climb);
            QTest::mouseRelease(button, Qt::LeftButton);
            QCOMPARE(controller.controls().climb, 0.0);
        }
        for (const int value : {0, 1, 250, 999, 1000})
            QCOMPARE(FlightControlPanel::sliderValueFor(FlightControlPanel::heightAt(value)), value);
    }

    void pausesAndRestarts()
    {
        FlightController controller;
        FlightControlPanel panel(controller);
        QCOMPARE(panel.pauseButton()->text(), QStringLiteral("Pause"));
        panel.pauseButton()->click();
        QVERIFY(controller.state().paused);
        QCOMPARE(panel.pauseButton()->text(), QStringLiteral("Continue"));
        panel.pauseButton()->click();
        QVERIFY(!controller.state().paused);
    }

    // --- keyboard ----------------------------------------------------------------------------------

    void fliesWithTheKeyboard()
    {
        QWidget window;
        QWidget view(&window);
        FlightController controller;
        FlightControlPanel panel(controller, &window);
        new KeyboardPilot(&window, controller, panel);
        QSignalSpy restart(&panel, &FlightControlPanel::restartRequested);

        QTest::keyPress(&view, Qt::Key_Left);
        QVERIFY(controller.controls().turn < -0.5);
        QTest::keyPress(&view, Qt::Key_Up);
        QVERIFY(controller.controls().pitch > 0.3 && controller.controls().turn < -0.3);
        QTest::keyRelease(&view, Qt::Key_Left);
        QTest::keyRelease(&view, Qt::Key_Up);
        QTRY_COMPARE_WITH_TIMEOUT(controller.controls().turn, 0.0, 2000);

        for (const auto& [key, climb] : {std::pair{Qt::Key_PageUp, 1.0}, {Qt::Key_PageDown, -1.0}, {Qt::Key_W, 1.0}, {Qt::Key_S, -1.0}}) {
            QTest::keyPress(&view, key);
            QCOMPARE(controller.controls().climb, climb);
            QTest::keyRelease(&view, key);
            QCOMPARE(controller.controls().climb, 0.0);
        }
        QTest::keyPress(panel.speedSlider(), Qt::Key_PageUp); // also while a slider has the focus
        QCOMPARE(controller.controls().climb, 1.0);
        QTest::keyRelease(panel.speedSlider(), Qt::Key_PageUp);

        const double speed = controller.controls().airspeedMps;
        QTest::keyClick(&view, Qt::Key_Plus);
        QVERIFY(controller.controls().airspeedMps > speed);
        QTest::keyClick(&view, Qt::Key_Space);
        QVERIFY(controller.state().paused);
        QTest::keyClick(&view, Qt::Key_Home);
        QCOMPARE(restart.count(), 1);

        const int before = panel.speedSlider()->value();
        QTest::keyClick(panel.speedSlider(), Qt::Key_Right); // a focused slider keeps its arrow keys
        QVERIFY(panel.speedSlider()->value() != before);
        QCOMPARE(controller.controls().turn, 0.0);
    }

    // --- MapSimWidget ------------------------------------------------------------------------------

    void startsAtTheHomeOfTheMap()
    {
        const LanguageManager languages; // sets the number format; without it the computer's own applies
        MapSimWidget widget;
        QSignalSpy spy(&widget, &MapSimWidget::stateChanged);
        widget.setCatalog(testCatalog());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(widget.state().position, GeoPoint({35.7, 51.4, 2500.0}));
        QCOMPARE(widget.state().headingDeg, 30.0);
        QVERIFY2(widget.hud()->text().contains(QStringLiteral("2,500 m")), qPrintable(widget.hud()->text()));
        QCOMPARE(widget.mapRenderer()->backendName(), QStringLiteral("placeholder"));
        QCOMPARE(widget.map2DView()->backendName(), QStringLiteral("vector"));
    }

    void goesToPlacesOnTheMapOnly()
    {
        MapSimWidget widget;
        widget.setCatalog(testCatalog());
        QVERIFY(widget.setPosition({35.8, 51.5, 3000.0}));
        QCOMPARE(widget.state().position.altitudeM, 3000.0);
        QVERIFY(!widget.setPosition({40.18, 44.51, 3000.0})); // Yerevan is on another map
        QVERIFY(!widget.setPosition({120.0, 51.4, 3000.0}));
        QCOMPARE(widget.state().position.latitudeDeg, 35.8);
        widget.restart();
        QCOMPARE(widget.state().position.latitudeDeg, 35.7);
    }

    void visitsAPlace()
    {
        MapSimWidget widget;
        widget.setCatalog(testCatalog());
        const Place tower{{35.7447, 51.3753, 0.0}, {QStringLiteral("Milad Tower"), {}}, Place::Kind::District, 0};
        widget.visit(tower);
        SimulationState state = widget.state();
        QCOMPARE(state.headingDeg, 30.0); // the flight goes on
        QVERIFY(state.position.latitudeDeg < tower.position.latitudeDeg && state.position.longitudeDeg < tower.position.longitudeDeg);
        GeoPoint level = tower.position;
        level.altitudeM = state.position.altitudeM;
        const double away = Wgs84::chordDistanceM(state.position, level);
        QVERIFY2(away > 300.0 && away < 1700.0, qPrintable(QString::number(away)));

        // At the southern edge there is no room before the place: it comes from the other side.
        const Place edge{{35.565, 51.4, 0.0}, {QStringLiteral("Edge"), {}}, Place::Kind::District, 0};
        widget.visit(edge);
        state = widget.state();
        QCOMPARE(state.headingDeg, 210.0);
        QVERIFY(state.position.latitudeDeg > edge.position.latitudeDeg);
    }

    void speaksThreeLanguages()
    {
        LanguageManager languages;
        MapSimWidget widget;
        FlightControlPanel panel(widget.controller());
        widget.setCatalog(testCatalog());
        const auto check = [&](Language language, const QString& code, const QString& speed, const QString& pause) {
            QVERIFY(languages.setLanguage(language));
            QCoreApplication::processEvents(); // LanguageChange is posted to the widgets
            QVERIFY2(widget.hud()->text().contains(speed), qPrintable(widget.hud()->text()));
            QCOMPARE(widget.map2DView()->labelLanguage(), code);
            QCOMPARE(panel.pauseButton()->text(), pause);
        };
        check(Language::Armenian, QStringLiteral("hy"), QStringLiteral("Արագություն 0 կմ/ժ"), QStringLiteral("Դադար"));
        check(Language::Persian, QStringLiteral("fa"), QStringLiteral("سرعت ۰ کیلومتر/ساعت"), QStringLiteral("توقف"));
        check(Language::English, QStringLiteral("en"), QStringLiteral("Speed 0 km/h"), QStringLiteral("Pause"));
    }

    void hudReportsTheMapEdge()
    {
        FlightHud hud;
        SimulationState state;
        state.atMapEdge = true;
        hud.setState(state);
        QVERIFY(hud.text().contains(QStringLiteral("Edge of the map")));
        QVERIFY(hud.text().contains(QStringLiteral("—"))); // the ground height is unknown
        state.heightAboveGroundM = 120.0;
        state.paused = true;
        hud.setState(state);
        QVERIFY(hud.text().contains(QStringLiteral("120 m")) && hud.text().contains(QStringLiteral("Paused")));
    }

    void themeBringsItsFonts()
    {
        Theme::apply(*qApp);
        QVERIFY(QFontDatabase::families().contains(QStringLiteral("Vazirmatn")));
        QVERIFY(QFontDatabase::families().contains(QStringLiteral("Noto Sans Armenian")));
        QCOMPARE(QFontInfo(QApplication::font()).family(), QStringLiteral("Vazirmatn"));
    }
};

QTEST_MAIN(TestUi)
#include "tst_ui.moc"
