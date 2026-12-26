// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/city/City.h"

#include "terraglide/tiles/MbtilesReader.h"

namespace TerraGlide {

namespace {
constexpr size_t KeptTiles = 180;
} // namespace

std::shared_ptr<const City> City::load(const DataCatalog& catalog)
{
    const auto read = [](const DataLayer& layer, QHash<TileId, QByteArray>& into) {
        MbtilesReader reader;
        if (!layer.exists || !reader.open(layer.absolutePath) || reader.maximumZoom() != CityTile::Zoom)
            return false;
        reader.forEachTile(CityTile::Zoom, [&into](int x, int y, const QByteArray& data) {
            into.insert({CityTile::Zoom, x, y}, data);
        });
        return !into.isEmpty();
    };
    const std::shared_ptr<City> city(new City());
    city->m_bounds = catalog.bounds();
    city->m_style = catalog.cityStyle();
    for (const DataLayer& layer : catalog.layersOf(LayerKind::VectorTiles)) {
        if (read(layer, city->m_basemap))
            break;
    }
    if (city->m_basemap.isEmpty())
        return nullptr;
    for (const DataLayer& layer : catalog.layersOf(LayerKind::Buildings))
        city->m_hasBuildingsFile = read(layer, city->m_buildings) || city->m_hasBuildingsFile;
    return city;
}

City::TilePtr City::tile(int x, int y) const
{
    const TileId id{CityTile::Zoom, x, y};
    const auto data = m_basemap.constFind(id);
    if (data == m_basemap.constEnd())
        return nullptr;

    std::promise<TilePtr> promise;
    {
        std::unique_lock lock(m_mutex);
        if (const auto found = m_tiles.constFind(id); found != m_tiles.constEnd()) {
            m_recent.splice(m_recent.begin(), m_recent, found->use);
            const std::shared_future<TilePtr> ready = found->tile;
            lock.unlock();
            return ready.get(); // another thread may still be building it
        }
        m_recent.push_front(id);
        m_tiles.insert(id, {promise.get_future().share(), m_recent.begin()});
        if (m_recent.size() > KeptTiles) {
            m_tiles.remove(m_recent.back());
            m_recent.pop_back();
        }
    }

    const auto basemap = VectorTile::decode(MbtilesReader::gunzip(*data),
                                            {QStringLiteral("landuse"), QStringLiteral("water"),
                                             QStringLiteral("roads"), QStringLiteral("buildings")});
    std::optional<VectorTile> buildings;
    if (m_hasBuildingsFile)
        buildings = VectorTile::decode(MbtilesReader::gunzip(m_buildings.value(id)));
    TilePtr tile;
    if (basemap)
        tile = std::make_shared<const CityTile>(
            CityTile::build(id, *basemap, buildings ? &*buildings : nullptr, m_style));
    promise.set_value(tile);
    return tile;
}

} // namespace TerraGlide
