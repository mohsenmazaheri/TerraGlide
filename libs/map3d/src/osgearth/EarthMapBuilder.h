// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"

#include <osg/ref_ptr>
#include <osgEarth/Map>

#include <string>

namespace TerraGlide {

/// Turns a DataCatalog into an osgEarth Map: elevation layers (with their vertical datum) and imagery
/// layers read through GDAL. Feature and vector-tile layers are drawn by later phases. Layers whose
/// file is missing are left out. Needs no OpenGL context.
class EarthMapBuilder
{
public:
    /// Calls osgEarth::initialize() once per process.
    static void initializeOsgEarth();

    [[nodiscard]] static osg::ref_ptr<osgEarth::Map> build(const DataCatalog& catalog);

    /// osgEarth's name for a catalog vertical datum ("EGM2008" -> "egm2008"; empty = ellipsoid).
    [[nodiscard]] static std::string verticalDatumName(const QString& catalogValue);
};

} // namespace TerraGlide
