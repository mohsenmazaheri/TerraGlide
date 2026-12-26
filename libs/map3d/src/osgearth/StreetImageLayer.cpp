// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/StreetImageLayer.h"

#include "terraglide/city/City.h"
#include "terraglide/city/GroundPainter.h"
#include "terraglide/tiles/WebMercator.h"

#include <cstring>
#include <osgEarth/Profile>

namespace TerraGlide {

StreetImageLayer::StreetImageLayer(std::shared_ptr<const City> city)
    : osgEarth::ImageLayer(&m_layerOptions, &m_originalOptions), m_city(std::move(city))
{
    osgEarth::ImageLayer::init();
    setName("streets");
    setCachePolicy(osgEarth::CachePolicy::NO_CACHE);
}

osgEarth::Status StreetImageLayer::openImplementation()
{
    const osgEarth::Status parent = osgEarth::ImageLayer::openImplementation();
    if (parent.isError())
        return parent;
    setProfile(osgEarth::Profile::create(osgEarth::Profile::GLOBAL_GEODETIC));
    const GeoBounds& b = m_city->bounds();
    const osgEarth::GeoExtent extent(osgEarth::SpatialReference::get("wgs84"), b.west, b.south, b.east,
                                     b.north);
    setDataExtents({osgEarth::DataExtent(extent, FirstLevel, LastLevel)});
    return osgEarth::Status::NoError;
}

osgEarth::GeoImage StreetImageLayer::createImageImplementation(const osgEarth::TileKey& key,
                                                               osgEarth::ProgressCallback*) const
{
    if (key.getLOD() < FirstLevel || key.getLOD() > LastLevel)
        return osgEarth::GeoImage::INVALID;
    // Latitude and mercator are straight lines to each other within a tile (error below half a metre).
    const osgEarth::GeoExtent& extent = key.getExtent();
    const QRectF world(WebMercator::toWorld(extent.yMax(), extent.xMin()),
                       WebMercator::toWorld(extent.yMin(), extent.xMax()));
    const QImage painted = GroundPainter::paint(*m_city, world, static_cast<int>(getTileSize()))
                               .convertToFormat(QImage::Format_RGBA8888);

    osg::ref_ptr<osg::Image> image = new osg::Image();
    image->allocateImage(painted.width(), painted.height(), 1, GL_RGBA, GL_UNSIGNED_BYTE);
    image->setInternalTextureFormat(GL_RGBA8);
    for (int row = 0; row < painted.height(); ++row) // OSG images start at the bottom
        std::memcpy(image->data(0, painted.height() - 1 - row), painted.constScanLine(row),
                    static_cast<size_t>(painted.width()) * 4);
    return osgEarth::GeoImage(image.get(), extent);
}

} // namespace TerraGlide
