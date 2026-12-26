// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/geocore/Angles.h"
#include "terraglide/geocore/GeoBounds.h"
#include "terraglide/geocore/Geodesy.h"
#include "terraglide/geocore/LocalFrame.h"

#include <QTest>

#include <cmath>

using namespace TerraGlide;

namespace {
constexpr double MetreTolerance = 1e-4;  // 0.1 mm
constexpr double DegreeTolerance = 1e-9; // ~0.1 mm on the ground
const GeoPoint Azadi{35.6997, 51.3380, 1200.0};
} // namespace

class TestGeocore : public QObject
{
    Q_OBJECT

private slots:
    void normalizesAngles_data()
    {
        QTest::addColumn<double>("input");
        QTest::addColumn<double>("wrapped360");
        QTest::addColumn<double>("wrapped180");
        QTest::newRow("zero") << 0.0 << 0.0 << 0.0;
        QTest::newRow("full turn") << 360.0 << 0.0 << 0.0;
        QTest::newRow("negative") << -90.0 << 270.0 << -90.0;
        QTest::newRow("over a turn") << 725.0 << 5.0 << 5.0;
        QTest::newRow("half turn") << 180.0 << 180.0 << -180.0;
        QTest::newRow("just below") << 359.5 << 359.5 << -0.5;
    }

    void normalizesAngles()
    {
        QFETCH(double, input);
        QFETCH(double, wrapped360);
        QFETCH(double, wrapped180);
        QCOMPARE(normalizeDegrees360(input), wrapped360);
        QCOMPARE(normalizeDegrees180(input), wrapped180);
    }

    void takesTheShortestTurn()
    {
        QCOMPARE(angleDifferenceDegrees(350.0, 10.0), 20.0);
        QCOMPARE(angleDifferenceDegrees(10.0, 350.0), -20.0);
        QCOMPARE(angleDifferenceDegrees(90.0, 90.0), 0.0);
    }

    void convertsKnownPointsToEcef()
    {
        const Ecef equator = Wgs84::toEcef({0.0, 0.0, 0.0});
        QVERIFY(std::abs(equator.x - Wgs84::SemiMajorAxisM) < MetreTolerance);
        QVERIFY(std::abs(equator.y) < MetreTolerance);
        QVERIFY(std::abs(equator.z) < MetreTolerance);

        const Ecef northPole = Wgs84::toEcef({90.0, 0.0, 100.0});
        QVERIFY(std::abs(northPole.z - (Wgs84::SemiMinorAxisM + 100.0)) < MetreTolerance);

        const Ecef east = Wgs84::toEcef({0.0, 90.0, 0.0});
        QVERIFY(std::abs(east.y - Wgs84::SemiMajorAxisM) < MetreTolerance);
    }

    void roundTripsThroughEcef_data()
    {
        QTest::addColumn<double>("lat");
        QTest::addColumn<double>("lon");
        QTest::addColumn<double>("alt");
        QTest::newRow("Azadi tower") << Azadi.latitudeDeg << Azadi.longitudeDeg << Azadi.altitudeM;
        QTest::newRow("Tochal summit") << 35.8865 << 51.4072 << 3964.0;
        QTest::newRow("cruise altitude") << 35.7 << 51.4 << 11000.0;
        QTest::newRow("southern, western") << -33.8688 << -70.6693 << 520.0;
        QTest::newRow("below the ellipsoid") << 31.5 << 35.5 << -430.0;
        QTest::newRow("near the pole") << 89.9 << 10.0 << 50.0;
        QTest::newRow("date line") << 10.0 << 179.999 << 0.0;
        QTest::newRow("south pole") << -90.0 << 0.0 << 2835.0;
    }

    void roundTripsThroughEcef()
    {
        QFETCH(double, lat);
        QFETCH(double, lon);
        QFETCH(double, alt);
        const GeoPoint back = Wgs84::fromEcef(Wgs84::toEcef({lat, lon, alt}));
        QVERIFY2(std::abs(back.latitudeDeg - lat) < DegreeTolerance, qPrintable(QString::number(back.latitudeDeg, 'g', 15)));
        if (std::abs(lat) < 90.0)
            QVERIFY2(std::abs(back.longitudeDeg - lon) < DegreeTolerance, qPrintable(QString::number(back.longitudeDeg, 'g', 15)));
        QVERIFY2(std::abs(back.altitudeM - alt) < MetreTolerance, qPrintable(QString::number(back.altitudeM, 'g', 15)));
    }

    void measuresChordDistance()
    {
        const GeoPoint up{Azadi.latitudeDeg, Azadi.longitudeDeg, Azadi.altitudeM + 1000.0};
        QVERIFY(std::abs(Wgs84::chordDistanceM(Azadi, up) - 1000.0) < MetreTolerance);
        QCOMPARE(Wgs84::chordDistanceM(Azadi, Azadi), 0.0);
    }

    void validatesGeoPoints()
    {
        QVERIFY(Azadi.isValid());
        QVERIFY(!GeoPoint({91.0, 0.0, 0.0}).isValid());
        QVERIFY(!GeoPoint({0.0, -181.0, 0.0}).isValid());
    }

    void boundsClampAndShrink()
    {
        const GeoBounds bounds{51.0, 35.0, 52.0, 36.0};
        QVERIFY(bounds.isValid());
        QVERIFY(!GeoBounds({52.0, 35.0, 51.0, 36.0}).isValid());
        QVERIFY(bounds.contains(bounds.center()));
        const GeoPoint outside{36.4, 50.0, 700.0};
        QVERIFY(!bounds.contains(outside));
        QCOMPARE(bounds.clamped(outside), GeoPoint({36.0, 51.0, 700.0}));
        const GeoBounds inner = bounds.shrunk(0.1);
        QVERIFY(std::abs(inner.west - 51.1) < 1e-9 && std::abs(inner.north - 35.9) < 1e-9);
    }

    void mapsOriginToZeroInLocalFrame()
    {
        const LocalFrame frame(Azadi);
        const Enu enu = frame.toEnu(Azadi);
        QVERIFY(std::abs(enu.east) < MetreTolerance && std::abs(enu.north) < MetreTolerance &&
                std::abs(enu.up) < MetreTolerance);
    }

    void movesAlongLocalAxes()
    {
        const LocalFrame frame(Azadi);

        const GeoPoint north = frame.toGeo({0.0, 1000.0, 0.0});
        QVERIFY(north.latitudeDeg > Azadi.latitudeDeg);
        QVERIFY(std::abs(north.longitudeDeg - Azadi.longitudeDeg) < 1e-9);

        const GeoPoint east = frame.toGeo({1000.0, 0.0, 0.0});
        QVERIFY(east.longitudeDeg > Azadi.longitudeDeg);

        const GeoPoint up = frame.toGeo({0.0, 0.0, 500.0});
        QVERIFY(std::abs(up.altitudeM - (Azadi.altitudeM + 500.0)) < MetreTolerance);
        QVERIFY(std::abs(up.latitudeDeg - Azadi.latitudeDeg) < DegreeTolerance);
    }

    void roundTripsThroughLocalFrame()
    {
        const LocalFrame frame(Azadi);
        const Enu offset{-12345.6, 7890.1, 2500.0};
        const Enu back = frame.toEnu(frame.toGeo(offset));
        QVERIFY(std::abs(back.east - offset.east) < 1e-3);
        QVERIFY(std::abs(back.north - offset.north) < 1e-3);
        QVERIFY(std::abs(back.up - offset.up) < 1e-3);
    }
};

QTEST_APPLESS_MAIN(TestGeocore)
#include "tst_geocore.moc"
