// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/TerrainHeights.h"

#include "osgearth/EarthMapBuilder.h"

#include <gdal_priv.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace TerraGlide {

std::optional<TerrainHeights::Grid> TerrainHeights::read(const DataLayer& layer)
{
    const std::unique_ptr<GDALDataset> file(
        GDALDataset::Open(layer.absolutePath.toUtf8().constData(), GDAL_OF_RASTER | GDAL_OF_READONLY));
    std::array<double, 6> transform{};
    if (!file || file->GetRasterCount() < 1 || file->GetGeoTransform(transform.data()) != CE_None)
        return std::nullopt;
    const OGRSpatialReference* srs = file->GetSpatialRef();
    if (srs && !srs->IsGeographic())
        return std::nullopt; // the data tools always write longitude/latitude grids

    Grid grid;
    grid.width = file->GetRasterXSize();
    grid.height = file->GetRasterYSize();
    grid.stepX = transform[1];
    grid.stepY = -transform[5];
    grid.west = transform[0] + grid.stepX / 2.0;
    grid.north = transform[3] - grid.stepY / 2.0;
    if (grid.width < 2 || grid.height < 2 || grid.stepX <= 0.0 || grid.stepY <= 0.0)
        return std::nullopt;

    GDALRasterBand* band = file->GetRasterBand(1);
    int hasNoData = 0;
    const double noData = band->GetNoDataValue(&hasNoData);
    if (hasNoData)
        grid.noData = noData;
    grid.values.resize(static_cast<size_t>(grid.width) * static_cast<size_t>(grid.height));
    if (band->RasterIO(GF_Read, 0, 0, grid.width, grid.height, grid.values.data(), grid.width, grid.height, GDT_Float32,
                       0, 0) != CE_None)
        return std::nullopt;
    if (const std::string datum = EarthMapBuilder::verticalDatumName(layer.verticalDatum); !datum.empty())
        grid.datum = osgEarth::VerticalDatum::get(datum);
    return grid;
}

void TerrainHeights::load(const DataCatalog& catalog)
{
    EarthMapBuilder::initializeOsgEarth(); // registers GDAL and the vertical datums
    m_grids.clear();
    for (const DataLayer& layer : catalog.layersOf(LayerKind::Elevation)) {
        if (!layer.exists)
            continue;
        if (auto grid = read(layer))
            m_grids.push_back(std::move(*grid));
    }
    std::sort(m_grids.begin(), m_grids.end(), [](const Grid& a, const Grid& b) { return a.stepX < b.stepX; });
}

std::optional<double> TerrainHeights::Grid::at(const GeoPoint& point) const
{
    const double x = (point.longitudeDeg - west) / stepX;
    const double y = (north - point.latitudeDeg) / stepY;
    if (!(x >= 0.0 && y >= 0.0 && x <= width - 1.0 && y <= height - 1.0))
        return std::nullopt;
    const int column = std::min(static_cast<int>(x), width - 2);
    const int row = std::min(static_cast<int>(y), height - 2);
    const auto value = [this](int c, int r) {
        return static_cast<double>(values[static_cast<size_t>(r) * static_cast<size_t>(width) + static_cast<size_t>(c)]);
    };
    const std::array<double, 4> corners{value(column, row), value(column + 1, row), value(column, row + 1),
                                        value(column + 1, row + 1)};
    for (const double corner : corners) {
        if (!std::isfinite(corner) || (noData && corner == *noData))
            return std::nullopt;
    }
    const double fx = x - column;
    const double fy = y - row;
    const double sea = (corners[0] * (1.0 - fx) + corners[1] * fx) * (1.0 - fy) +
                       (corners[2] * (1.0 - fx) + corners[3] * fx) * fy;
    return datum ? datum->msl2hae(point.latitudeDeg, point.longitudeDeg, sea) : sea;
}

std::optional<double> TerrainHeights::at(const GeoPoint& point) const
{
    for (const Grid& grid : m_grids) {
        if (const auto height = grid.at(point))
            return height;
    }
    return std::nullopt;
}

} // namespace TerraGlide
