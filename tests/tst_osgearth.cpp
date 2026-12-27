// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/CityMesh.h"
#include "osgearth/EarthMapBuilder.h"
#include "osgearth/GliderModel.h"
#include "osgearth/OsgEarthRenderer.h"
#include "terraglide/map3d/IMapRenderer.h"

#include <algorithm>
#include <cmath>
#include <osg/ComputeBoundsVisitor>
#include <osg/Geometry>
#include <osgEarth/ElevationLayer>
#include <osgEarth/GDAL>
#include <osgEarth/ImageLayer>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QWidget>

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

    void readsFilesInAnyAlphabet()
    {
        QTemporaryDir root;
        const QDir folder(root.filePath(QStringLiteral("نقشه‌ها Քարտեզներ")));
        QVERIFY(folder.mkpath(QStringLiteral(".")));
        QFile dem(folder.filePath(QStringLiteral("dem.asc")));
        QVERIFY(dem.open(QIODevice::WriteOnly));
        dem.write("ncols 2\nnrows 2\nxllcorner 44.0\nyllcorner 40.0\ncellsize 0.5\n700 700\n700 700\n");
        dem.close();
        QFile srs(folder.filePath(QStringLiteral("dem.prj")));
        QVERIFY(srs.open(QIODevice::WriteOnly));
        srs.write(
            R"(GEOGCS["WGS 84",DATUM["WGS_1984",SPHEROID["WGS 84",6378137,298.257223563]],PRIMEM["Greenwich",0],UNIT["degree",0.0174532925199433]])");
        srs.close();
        const auto catalog =
            DataCatalog::fromJson(R"({"version": 1, "name": "Far", "bounds": [44, 40, 45, 41],
            "layers": [{"id": "dem", "kind": "elevation", "path": "dem.asc"}]})",
                                  folder);
        QVERIFY(catalog);
        TerrainHeights heights;
        heights.load(*catalog);
        QCOMPARE(heights.at({40.5, 44.5, 0.0}), std::optional(700.0));
        auto map = EarthMapBuilder::build(*catalog);
        const osg::ref_ptr<osgEarth::ElevationLayer> layer = map->getLayer<osgEarth::ElevationLayer>();
        QVERIFY(layer);
        QVERIFY2(layer->isOpen(), layer->getStatus().message().c_str());
        EarthMapBuilder::closeFiles(*map);
        QVERIFY(!layer->isOpen());
        map = nullptr;
        QVERIFY(dem.remove()); // Windows refuses while a file is open
    }

    void buildsHousesAndTrees()
    {
        // Flat ground at 1000 m around one house with a courtyard, one bungalow and a tree.
        QTemporaryDir root;
        QFile dem(root.filePath(QStringLiteral("dem.asc")));
        QVERIFY(dem.open(QIODevice::WriteOnly));
        dem.write("ncols 3\nnrows 3\nxllcorner 44.0\nyllcorner 39.6\ncellsize 0.4\n1000 1000 1000\n1000 1000 "
                  "1000\n1000 1000 1000\n");
        dem.close();
        const auto catalog =
            DataCatalog::fromJson(R"({"version": 1, "name": "Flat", "bounds": [44, 40, 45, 41],
            "layers": [{"id": "dem", "kind": "elevation", "path": "dem.asc"}]})",
                                  QDir(root.path()));
        QVERIFY(catalog);
        TerrainHeights heights;
        heights.load(*catalog);

        CityTile tile;
        tile.id = {CityTile::Zoom, 20437, 12342};
        tile.sizeM = {930.0, 930.0};
        CityBuilding block;
        block.outline = {{0, 0}, {40, 0}, {40, 40}, {0, 40}};
        block.holes = {{{10, 10}, {10, 30}, {30, 30}, {30, 10}}};
        block.box = block.outline.boundingRect();
        block.heightM = 30.0;
        CityBuilding bungalow;
        bungalow.outline = {{-30, 0}, {-18, 0}, {-18, 9}, {-30, 9}};
        bungalow.box = bungalow.outline.boundingRect();
        bungalow.heightM = 3.0;
        tile.buildings = {block, bungalow};
        tile.trees = {{{100.0, 100.0}, 8.0, 7}};
        CityStyle style;
        style.pitchedRoofs = 1.0;

        QCOMPARE(CityMesh::baseHeight(tile, block, heights), std::optional(1000.0));
        const auto houses = CityMesh::buildings(tile, style, heights);
        const auto trees = CityMesh::trees(tile, heights);
        QVERIFY(houses && trees);
        const osg::BoundingBox box = houses->getBoundingBox();
        QVERIFY(std::abs(box.xMin() + 30.6F) < 0.5F &&
                std::abs(box.xMax() - 40.0F) < 0.01F); // eaves stand out
        QVERIFY(box.zMin() < 1000.0F && box.zMax() >= 1030.0F && box.zMax() < 1034.0F);
        QVERIFY(trees->getBoundingBox().zMax() > 1007.0F && trees->getBoundingBox().zMax() < 1013.0F);
        for (const auto& mesh : {houses, trees}) {
            const auto* indices = dynamic_cast<const osg::DrawElementsUInt*>(mesh->getPrimitiveSet(0));
            QVERIFY(indices && !indices->empty() && indices->size() % 3 == 0);
            QVERIFY(*std::max_element(indices->begin(), indices->end()) <
                    mesh->getVertexArray()->getNumElements());
        }
        QVERIFY(!CityMesh::buildings(CityTile(), style, heights)); // an empty tile has no mesh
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
        QTest::newRow("Republic Square, Yerevan")
            << QStringLiteral("yerevan") << GeoPoint{40.1777, 44.5126, 0.0} << 1015.0;
        QTest::newRow("Mount Ararat")
            << QStringLiteral("yerevan") << GeoPoint{39.7019, 44.2983, 0.0} << 5140.0;
        QTest::newRow("Azadi Square, Tehran")
            << QStringLiteral("tehran") << GeoPoint{35.6997, 51.3380, 0.0} << 1185.0;
        QTest::newRow("Tochal") << QStringLiteral("tehran") << GeoPoint{35.8836, 51.4195, 0.0} << 3930.0;
    }

    void knowsTheGroundHeight()
    {
        QFETCH(QString, id);
        QFETCH(GeoPoint, place);
        QFETCH(double, aboveEllipsoid);
        const auto catalog =
            DataCatalog::load(QStringLiteral(TG_SOURCE_DIR "/resources/catalogs/%1.json").arg(id),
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
