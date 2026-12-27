// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/maps/MapArea.h"

#include <atomic>
#include <memory>
#include <QString>

namespace TerraGlide {

struct MapSources;

/// What has to be downloaded for the map of an area, and how large it is.
struct MapPlan
{
    MapArea area;
    MapSize size = MapSize::Medium;
    GeoBounds bounds; ///< of the city: the 2D map, streets and houses, sharp satellite images
    GeoBounds region; ///< the wider land up to the horizon

    // Bytes to download. Exact for the 2D map and the extra buildings, estimated for the others.
    quint64 basemapBytes = 0;
    quint64 elevationBytes = 0;
    quint64 imageryBytes = 0;
    quint64 buildingsBytes = 0; ///< 0 when Microsoft has none here
    bool withBuildings = false; ///< the user's choice

    [[nodiscard]] quint64 downloadBytes() const;
    [[nodiscard]] quint64 installedBytes() const; ///< estimate
    /// Needed while the map is being made: the installed map and temporary files.
    [[nodiscard]] quint64 workBytes() const;

    std::shared_ptr<const MapSources> sources;
};

/// Asks the servers what they have for an area. Blocks for some seconds: call it from a worker thread.
/// Throws MapError or MapCancelled (see Http.h). `cacheFolder` keeps the list of building files.
MapPlan planMap(const MapArea& area, MapSize size, const QString& cacheFolder,
                const std::atomic_bool& cancelled);

} // namespace TerraGlide
