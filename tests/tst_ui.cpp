// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/i18n/LanguageManager.h"
#include "terraglide/map2d/IMap2DView.h"
#include "terraglide/map3d/IMapRenderer.h"
#include "terraglide/ui/MapSimWidget.h"

#include <QApplication>
#include <QLabel>
#include <QSignalSpy>
#include <QTest>

using namespace TerraGlide;

namespace {

DataCatalog demoCatalog()
{
    const QByteArray json = R"({"version": 1, "name": "Tehran", "bounds": [51.15, 35.55, 51.65, 35.95],
        "home": {"lat": 35.6997, "lon": 51.338, "alt": 2500},
        "layers": [{"id": "dem", "kind": "elevation", "path": "missing/dem.tif"},
                   {"id": "base", "kind": "vectorTiles", "path": "missing/base.mbtiles"}]})";
    return *DataCatalog::fromJson(json, QDir::current());
}

} // namespace

class TestUi : public QObject
{
    Q_OBJECT

private slots:
    void createsBothViews()
    {
        MapSimWidget widget;
        QVERIFY(widget.mapRenderer());
        QVERIFY(widget.map2DView());
        QCOMPARE(widget.mapRenderer()->backendName(), QStringLiteral("placeholder"));
        QCOMPARE(widget.map2DView()->backendName(), QStringLiteral("placeholder"));
        QCOMPARE(widget.mapRenderer()->widget()->parentWidget()->parentWidget(), &widget); // inside the splitter
    }

    void goesHomeWhenACatalogIsSet()
    {
        MapSimWidget widget;
        QSignalSpy spy(&widget, &MapSimWidget::stateChanged);
        widget.setCatalog(demoCatalog());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(widget.state().position, GeoPoint({35.6997, 51.338, 2500.0}));
        QVERIFY(widget.catalog().has_value());
        QVERIFY(widget.hudText().contains(QStringLiteral("35.6997° N")));
        QVERIFY(widget.hudText().contains(QStringLiteral("2,500 m")));

        auto* placeholder3d = qobject_cast<QLabel*>(widget.mapRenderer()->widget());
        QVERIFY(placeholder3d && placeholder3d->text().contains(QStringLiteral("Tehran")));
    }

    void movesToValidPositionsOnly()
    {
        MapSimWidget widget;
        QVERIFY(widget.setPosition({35.8, 51.4, 3000.0}));
        QCOMPARE(widget.state().position.altitudeM, 3000.0);
        QVERIFY(!widget.setPosition({120.0, 51.4, 3000.0}));
        QCOMPARE(widget.state().position.latitudeDeg, 35.8);

        SimulationState invalid;
        invalid.position = {0.0, 500.0, 0.0};
        widget.setState(invalid);
        QCOMPARE(widget.state().position.latitudeDeg, 35.8);
    }

    void switchesCameraModes()
    {
        MapSimWidget widget;
        QSignalSpy spy(&widget, &MapSimWidget::stateChanged);
        widget.setCameraMode(CameraMode::Orbit);
        widget.setCameraMode(CameraMode::Orbit);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(widget.state().mode, CameraMode::Orbit);
        QVERIFY(widget.hudText().contains(QStringLiteral("Orbit")));
    }

    void showsPause()
    {
        MapSimWidget widget;
        SimulationState state;
        state.position = {35.7, 51.3, 1000.0};
        state.paused = true;
        widget.setState(state);
        QVERIFY(widget.hudText().contains(QStringLiteral("Paused")));
    }

    void retranslatesWhenTheLanguageChanges()
    {
        LanguageManager languages;
        MapSimWidget widget;
        widget.setCatalog(demoCatalog());
        QCOMPARE(widget.map2DView()->labelLanguage(), QStringLiteral("en"));

        QVERIFY(languages.setLanguage(Language::Persian));
        QCoreApplication::processEvents(); // LanguageChange is posted to the widgets
        QVERIFY2(widget.hudText().contains(QStringLiteral("عرض جغرافیایی")), qPrintable(widget.hudText()));
        QVERIFY(widget.hudText().contains(QStringLiteral("۳۵٫۶۹۹۷° شمالی")));
        QCOMPARE(widget.map2DView()->labelLanguage(), QStringLiteral("fa"));
        auto* placeholder3d = qobject_cast<QLabel*>(widget.mapRenderer()->widget());
        QVERIFY(placeholder3d->text().contains(QStringLiteral("نمای سه‌بعدی")));

        QVERIFY(languages.setLanguage(Language::English));
        QCoreApplication::processEvents();
        QVERIFY(widget.hudText().contains(QStringLiteral("Latitude")));
        QCOMPARE(widget.map2DView()->labelLanguage(), QStringLiteral("en"));
    }

    void namesCameraModes()
    {
        QCOMPARE(MapSimWidget::cameraModeName(CameraMode::Fly), QStringLiteral("Fly"));
        QCOMPARE(MapSimWidget::cameraModeName(CameraMode::TopDown), QStringLiteral("Top-down"));
    }
};

QTEST_MAIN(TestUi)
#include "tst_ui.moc"
