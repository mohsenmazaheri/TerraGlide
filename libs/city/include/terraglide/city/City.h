// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/city/CityTile.h"
#include "terraglide/data/DataCatalog.h"

#include <future>
#include <list>
#include <memory>
#include <mutex>
#include <QByteArray>
#include <QHash>

namespace TerraGlide {

/// The city of a map. Keeps the compressed vector tiles in memory (some 20 MB) and builds CityTiles on
/// demand; the latest ones stay in memory. Safe to use from several threads.
class City
{
public:
    using TilePtr = std::shared_ptr<const CityTile>;

    /// nullptr when the catalog has no basemap with zoom 15.
    static std::shared_ptr<const City> load(const DataCatalog& catalog);

    /// Builds the tile or returns it from memory; nullptr where the map has none.
    [[nodiscard]] TilePtr tile(int x, int y) const;
    [[nodiscard]] bool contains(int x, int y) const { return m_basemap.contains({CityTile::Zoom, x, y}); }
    [[nodiscard]] const GeoBounds& bounds() const { return m_bounds; }
    [[nodiscard]] const CityStyle& style() const { return m_style; }

private:
    City() = default;

    struct Entry
    {
        std::shared_future<TilePtr> tile;
        std::list<TileId>::iterator use;
    };

    QHash<TileId, QByteArray> m_basemap;
    QHash<TileId, QByteArray> m_buildings;
    bool m_hasBuildingsFile = false;
    GeoBounds m_bounds;
    CityStyle m_style;
    mutable std::mutex m_mutex;
    mutable QHash<TileId, Entry> m_tiles;
    mutable std::list<TileId> m_recent; ///< latest first
};

} // namespace TerraGlide
