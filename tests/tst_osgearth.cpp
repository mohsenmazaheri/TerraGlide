// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/EarthMapBuilder.h"
#include "osgearth/GliderModel.h"
#include "osgearth/OsgEarthRenderer.h"
#include "terraglide/map3d/IMapRenderer.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QWidget>

#include <osg/ComputeBoundsVisitor>
#include <osgEarth/ElevationLayer>
#include <osgEarth/GDAL>
#include <osgEarth/ImageLayer>

using namespace TerraGlide;

class TestOsgEarth : public QObject
{
    Q_OBJECT

private slots:
    void isTheDefaultRenderer()
    {
        QWidget parent;
        QCOMPARE(createMapRenderer(&parent)->backendName(), QStringLiteral("osgearth"));
        qputenv("TG_RENDERER", "placeholder");
        QCOMPARE(createMapRenderer(&parent)->backendName(), QStringLiteral("placeholder"));
        qunsetenv("TG_RENDERER");
    }

    void namesVerticalDatums()
    {
        QCOMPARE(EarthMapBuilder::verticalDatumName(QStringLiteral("EGM2008")), std::string("egm2008"));
        QCOMPARE(EarthMapBuilder::verticalDatumName(QStringLiteral(" egm96 ")), std::string("egm96"));
        QCOMPARE(EarthMapBuilder::verticalDatumName(QString()), std::string());
    }

    void buildsElevationAndImageryLayers()
    {
        QTemporaryDir root;
        for (const char* name : {"dem.tif", "img.tif"}) {
            QFile file(root.filePath(QString::fromLatin1(name)));
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        const QByteArray json = R"({"version": 1, "name": "Builder", "bounds": [51, 35, 52, 36], "layers": [
            {"id": "dem", "kind": "elevation", "path": "dem.tif", "verticalDatum": "EGM2008"},
            {"id": "img", "kind": "imagery", "path": "img.tif"},
            {"id": "gone", "kind": "imagery", "path": "missing.tif"},
            {"id": "places", "kind": "vectorTiles", "path": "places.mbtiles"}]})";
        const auto catalog = DataCatalog::fromJson(json, QDir(root.path()));
        QVERIFY(catalog);
        const osg::ref_ptr<osgEarth::Map> map = EarthMapBuilder::build(*catalog);
        osgEarth::LayerVector layers;
        map->getLayers(layers);
        QCOMPARE(layers.size(), size_t(2)); // missing files and the 2D map are left out
        auto* elevation = dynamic_cast<osgEarth::GDALElevationLayer*>(layers[0].get());
        QVERIFY(elevation);
        QCOMPARE(elevation->getVerticalDatum(), std::string("egm2008"));
        QVERIFY(dynamic_cast<osgEarth::GDALImageLayer*>(layers[1].get()));
    }

    void gliderHasRealSize()
    {
        osg::ComputeBoundsVisitor visitor;
        createGliderModel()->accept(visitor);
        const osg::BoundingBox box = visitor.getBoundingBox();
        const float span = box.xMax() - box.xMin();
        QVERIFY2(span > 8.0F && span < 12.0F, qPrintable(QString::number(span)));
        QVERIFY(box.zMax() > 6.0F && box.zMax() < 9.0F); // the canopy above ...
        QVERIFY(box.zMin() < 0.0F);                      // ... the pilot at the origin
    }

    void knowsTheGroundHeight_data()
    {
        QTest::addColumn<QString>("id");
        QTest::addColumn<GeoPoint>("place");
        QTest::addColumn<double>("aboveEllipsoid");
        QTest::newRow("Republic Square, Yerevan") << QStringLiteral("yerevan") << GeoPoint{40.1777, 44.5126, 0.0} << 1015.0;
        QTest::newRow("Mount Ararat") << QStringLiteral("yerevan") << GeoPoint{39.7019, 44.2983, 0.0} << 5140.0;
        QTest::newRow("Azadi Square, Tehran") << QStringLiteral("tehran") << GeoPoint{35.6997, 51.3380, 0.0} << 1185.0;
        QTest::newRow("Tochal") << QStringLiteral("tehran") << GeoPoint{35.8836, 51.4195, 0.0} << 3930.0;
    }

    void knowsTheGroundHeight()
    {
        QFETCH(QString, id);
        QFETCH(GeoPoint, place);
        QFETCH(double, aboveEllipsoid);
        const auto catalog = DataCatalog::load(QStringLiteral(TG_SOURCE_DIR "/resources/catalogs/%1.json").arg(id),
                                               QDir(QStringLiteral(TG_SOURCE_DIR "/data")));
        QVERIFY(catalog);
        if (!catalog->missingFiles().isEmpty())
            QSKIP("map data not built (tools/fetch-demo-data.sh)");
        OsgEarthRenderer renderer;
        renderer.loadCatalog(*catalog);
        const auto height = renderer.groundHeight(place);
        QVERIFY(height);
        QVERIFY2(std::abs(*height - aboveEllipsoid) < 60.0, qPrintable(QString::number(*height)));
        QVERIFY(!renderer.groundHeight({0.0, 0.0, 0.0}));
    }
};

QTEST_MAIN(TestOsgEarth)
#include "tst_osgearth.moc"
