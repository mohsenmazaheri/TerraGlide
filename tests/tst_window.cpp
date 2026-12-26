// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "MainWindow.h"

#include "terraglide/geocore/Geodesy.h"
#include "terraglide/map3d/IMapRenderer.h"
#include "terraglide/ui/FlightControlPanel.h"
#include "terraglide/ui/JoystickWidget.h"
#include "terraglide/ui/MapSimWidget.h"
#include "terraglide/ui/Theme.h"

#include <QApplication>
#include <QDir>
#include <QOpenGLWidget>
#include <QPushButton>
#include <QSlider>
#include <QTest>

using namespace TerraGlide;
using namespace TerraGlide::Demo;

namespace {

/// How many clearly different colours the 3D view shows: an empty view has a handful, terrain hundreds.
qsizetype colorsIn(QWidget* view)
{
    const QImage image = view->grab().toImage().scaled(96, 96).convertToFormat(QImage::Format_RGB32);
    QSet<QRgb> colors;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x)
            colors.insert(image.pixel(x, y) & 0xF8F8F8);
    }
    return colors.size();
}

/// Waits for the map. Single frames can be rich or empty while it loads and the camera moves, so ten in a row count.
bool showsTheMap(QWidget* view)
{
    int inARow = 0;
    return QTest::qWaitFor([&] { return (inARow = colorsIn(view) > 250 ? inARow + 1 : 0) >= 10; }, 15000);
}

} // namespace

/// The whole program on a real screen with OpenGL and the downloaded maps. Skipped by CTest and CI (no
/// graphics card there); run it with: bash tools/dev.sh window-test
class TestWindow : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        if (QGuiApplication::platformName() == QLatin1String("offscreen"))
            QSKIP("needs a screen and OpenGL");
        Theme::apply(*qApp);
    }

    void fliesOverBothCities()
    {
        LanguageManager languages;
        MainWindow window(languages);
        window.loadMaps(QStringLiteral(TG_SOURCE_DIR "/data"));
        FlightController& flight = window.mapSim()->controller();
        QWidget* view = window.mapSim()->mapRenderer()->widget();
        window.show();
        flight.start();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        // Changing maps, languages and cameras while flying.
        for (const char* map : {"yerevan", "tehran", "yerevan"}) {
            QVERIFY(window.showMap(QLatin1String(map)));
            QVERIFY2(window.statusText().isEmpty(), qPrintable(window.statusText()));
            for (const Language language : LanguageManager::all())
                QVERIFY(languages.setLanguage(language));
            for (const CameraMode mode : {CameraMode::Pilot, CameraMode::Orbit, CameraMode::TopDown, CameraMode::Fly}) {
                flight.setCameraMode(mode);
                QTest::qWait(150);
            }
            QVERIFY2(showsTheMap(view), map);
            const QImage frame = qobject_cast<QOpenGLWidget*>(view)->grabFramebuffer();
            int seeThrough = 0;
            for (int y = 0; y < frame.height(); y += 3) {
                for (int x = 0; x < frame.width(); x += 3)
                    seeThrough += qAlpha(frame.pixel(x, y)) < 255;
            }
            QCOMPARE(seeThrough, 0); // else the window shines through and bright ground gets coloured dots
            QVERIFY(flight.state().heightAboveGroundM && *flight.state().heightAboveGroundM > 100.0);
        }

        // A real mouse drag on the joystick turns the glider; letting go levels it out.
        JoystickWidget* stick = window.controls()->joystick();
        const QPoint middle = stick->rect().center();
        const double heading = flight.state().headingDeg;
        QTest::mousePress(stick, Qt::LeftButton, {}, middle);
        QTest::mouseMove(stick, middle + QPoint(50, 0));
        QTest::qWait(1500);
        QVERIFY(flight.state().rollDeg > 20.0);
        QTest::mouseRelease(stick, Qt::LeftButton, {}, middle + QPoint(50, 0));
        QVERIFY(flight.state().headingDeg != heading);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(flight.state().rollDeg) < 2.0, 5000);

        // The sliders change the speed of the glider and of time.
        window.controls()->speedSlider()->setValue(80);
        window.controls()->timeSlider()->setValue(20);
        const GeoPoint before = flight.state().position;
        QTest::qWait(1000);
        QVERIFY(flight.state().speedMps > 20.0);
        QVERIFY(Wgs84::chordDistanceM(before, flight.state().position) > 250.0);

        // The real button climbs, the slider goes low; the glider then flies over the roofs, not through them.
        window.controls()->speedSlider()->setValue(40);
        window.controls()->timeSlider()->setValue(1);
        const IMapRenderer* map = window.mapSim()->mapRenderer();
        QVERIFY(window.mapSim()->setPosition({40.1853, 44.5151, 1350.0})); // the opera of Yerevan
        QTRY_VERIFY_WITH_TIMEOUT(map->roofHeight({40.1860, 44.5150, 0.0}), 15000);
        const double height = *flight.state().heightAboveGroundM;
        QTest::mousePress(window.controls()->climbButton(), Qt::LeftButton);
        QTest::qWait(2000);
        QTest::mouseRelease(window.controls()->climbButton(), Qt::LeftButton);
        QVERIFY(*flight.state().heightAboveGroundM > height + 5.0);
        window.controls()->heightSlider()->setValue(0);
        QTRY_VERIFY_WITH_TIMEOUT(*flight.state().heightAboveGroundM < 60.0, 20000);
        window.controls()->timeSlider()->setValue(4);
        int overRoofs = 0;
        double closest = 1000.0;
        const auto watch = connect(&flight, &FlightController::stateChanged, this, [&](const SimulationState& state) {
            if (const auto roof = map->roofHeight(state.position)) {
                ++overRoofs;
                closest = std::min(closest, state.position.altitudeM - *roof);
            }
        });
        QTest::qWait(8000);
        disconnect(watch);
        qInfo() << "over roofs:" << overRoofs << "closest:" << closest << "m";
        QVERIFY(overRoofs > 20);
        QVERIFY2(closest > 0.0, qPrintable(QString::number(closest)));
        if (const QString file = qEnvironmentVariable("TG_SAVE_WINDOW"); !file.isEmpty())
            QVERIFY(window.grab().save(file));

        window.resize(1000, 700);
        QVERIFY(showsTheMap(view));
    }
};

QTEST_MAIN(TestWindow)
#include "tst_window.moc"
