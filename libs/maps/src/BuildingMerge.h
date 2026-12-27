// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoBounds.h"

#include <functional>
#include <QString>
#include <QStringList>

namespace TerraGlide {

struct MergedBuildings
{
    int fromOpenStreetMap = 0;
    int added = 0;
};

/// Joins the buildings of a basemap with Microsoft Building Footprints (gzipped lines of GeoJSON) into one
/// MBTiles file for the 3D view, like tools/basemap/merge_buildings.py. OpenStreetMap wins: a footprint is
/// only added where it has no building. Every building goes, uncut, into the zoom 15 tile that holds its
/// middle. `tick` is called now and then; it may throw to stop.
MergedBuildings mergeBuildings(const QString& basemap, const QStringList& footprints, const GeoBounds& bounds,
                               const QString& output, const std::function<void()>& tick);

} // namespace TerraGlide
