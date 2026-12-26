// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"

#include <osg/ref_ptr>
#include <osgEarth/Map>

#include <memory>
#include <string>

namespace TerraGlide {

class City;

/// Turns a DataCatalog into an osgEarth Map: elevation layers (with their vertical datum) and imagery
/// layers read through GDAL, and the painted streets of the city on top. Layers whose file is missing
/// are left out. Needs no OpenGL context.
class EarthMapBuilder
{
public:
    /// Calls osgEarth::initialize() once per process.
    static void initializeOsgEarth();

    [[nodiscard]] static osg::ref_ptr<osgEarth::Map> build(const DataCatalog& catalog,
                                                       const std::shared_ptr<const City>& city = nullptr);

    /// osgEarth's name for a catalog vertical datum ("EGM2008" -> "egm2008"; empty = ellipsoid).
    [[nodiscard]] static std::string verticalDatumName(const QString& catalogValue);
};

} // namespace TerraGlide
