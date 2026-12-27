// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "Pmtiles.h"
#include "Scenes.h"

#include <QList>
#include <QString>
#include <QUrl>

namespace TerraGlide {

/// One square degree of elevation.
struct ElevationCell
{
    QUrl url;
    quint64 bytes = 0;
    int south = 0;
    int west = 0;
    bool copernicus = true; ///< otherwise SRTM from Terrain Tiles, a gzip file
};

struct MapSources
{
    QUrl basemap;
    Pmtiles::Header basemapHeader;
    QList<Pmtiles::Located> tiles;
    QList<ElevationCell> elevation;
    QList<Scene> scenes;
    struct Footprints
    {
        QUrl url;
        quint64 bytes = 0;
    };
    QList<Footprints> buildings;
};

} // namespace TerraGlide
