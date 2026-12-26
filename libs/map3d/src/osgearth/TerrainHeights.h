// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"
#include "terraglide/geocore/GeoPoint.h"

#include <osg/ref_ptr>
#include <osgEarth/VerticalDatum>

#include <optional>
#include <vector>

namespace TerraGlide {

/// The elevation files of a catalog held in memory, for height questions asked many times per frame
/// (ground clearance, line of sight to place names). osgEarth's own ElevationPool reads tiles from disk
/// on demand, which stalls the picture. A city and its region need about 15 MB.
class TerrainHeights
{
public:
    void load(const DataCatalog& catalog);

    /// Height above the WGS84 ellipsoid; the most detailed file that covers the point wins.
    [[nodiscard]] std::optional<double> at(const GeoPoint& point) const;

private:
    struct Grid
    {
        int width = 0;
        int height = 0;
        double west = 0.0; ///< centre of the first column
        double north = 0.0; ///< centre of the first row
        double stepX = 0.0;
        double stepY = 0.0; ///< positive, southwards
        std::optional<double> noData;
        std::vector<float> values;
        osg::ref_ptr<const osgEarth::VerticalDatum> datum;

        [[nodiscard]] std::optional<double> at(const GeoPoint& point) const;
    };

    static std::optional<Grid> read(const DataLayer& layer);

    std::vector<Grid> m_grids; ///< finest first
};

} // namespace TerraGlide
