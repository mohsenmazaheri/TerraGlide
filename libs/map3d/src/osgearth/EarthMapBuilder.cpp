// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/EarthMapBuilder.h"

#include "osgearth/StreetImageLayer.h"

#include <osgEarth/Common>
#include <osgEarth/GDAL>

#include <mutex>

namespace TerraGlide {

void EarthMapBuilder::initializeOsgEarth()
{
    static std::once_flag once;
    std::call_once(once, [] { osgEarth::initialize(); });
}

std::string EarthMapBuilder::verticalDatumName(const QString& catalogValue)
{
    return catalogValue.trimmed().toLower().toStdString();
}

osg::ref_ptr<osgEarth::Map> EarthMapBuilder::build(const DataCatalog& catalog, const std::shared_ptr<const City>& city)
{
    initializeOsgEarth();
    osg::ref_ptr<osgEarth::Map> map = new osgEarth::Map();
    map->setMapName(catalog.name().toStdString());

    for (const DataLayer& layer : catalog.layers()) {
        if (!layer.exists)
            continue;
        const std::string path = layer.absolutePath.toStdString();
        switch (layer.kind) {
        case LayerKind::Elevation: {
            osg::ref_ptr<osgEarth::GDALElevationLayer> elevation = new osgEarth::GDALElevationLayer();
            elevation->setName(layer.id.toStdString());
            elevation->setURL(osgEarth::URI(path));
            if (const std::string datum = verticalDatumName(layer.verticalDatum); !datum.empty())
                elevation->setVerticalDatum(datum);
            map->addLayer(elevation.get());
            break;
        }
        case LayerKind::Imagery: {
            osg::ref_ptr<osgEarth::GDALImageLayer> imagery = new osgEarth::GDALImageLayer();
            imagery->setName(layer.id.toStdString());
            imagery->setURL(osgEarth::URI(path));
            map->addLayer(imagery.get());
            break;
        }
        case LayerKind::Features:
        case LayerKind::VectorTiles:
        case LayerKind::Buildings:
            break; // part of the city
        }
    }
    if (city)
        map->addLayer(new StreetImageLayer(city));
    return map;
}

} // namespace TerraGlide
