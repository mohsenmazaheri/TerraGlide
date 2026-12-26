// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <memory>
#include <osgEarth/ImageLayer>

namespace TerraGlide {

class City;

/// Streets, parks and shadows as an image layer over the satellite picture; painted when a tile is needed.
class StreetImageLayer final : public osgEarth::ImageLayer
{
public:
    static constexpr unsigned FirstLevel = 13; ///< about 10 m per pixel, like the satellite image
    static constexpr unsigned LastLevel = 18;  ///< about 0.3 m per pixel

    explicit StreetImageLayer(std::shared_ptr<const City> city);

protected:
    osgEarth::Status openImplementation() override;
    osgEarth::GeoImage createImageImplementation(const osgEarth::TileKey& key,
                                                 osgEarth::ProgressCallback* progress) const override;

private:
    // osgEarth keeps pointers to the options of the final class (what its META_Layer macro sets up).
    osgEarth::ImageLayer::Options m_layerOptions;
    osgEarth::ImageLayer::Options m_originalOptions;
    std::shared_ptr<const City> m_city;
};

} // namespace TerraGlide
