// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "osgearth/TerrainHeights.h"
#include "terraglide/city/City.h"

#include <memory>
#include <mutex>
#include <optional>
#include <osg/Group>
#include <osg/ref_ptr>
#include <QHash>
#include <QThreadPool>
#include <vector>

namespace TerraGlide {

/// The buildings and trees around the camera. Meshes are made on worker threads, nearest first, and leave
/// the scene again when the camera is far away. At the edge of the visible city houses grow out of the
/// ground instead of popping up.
class CityScene
{
public:
    static constexpr double BuildingRangeM = 5200.0;
    static constexpr double TreeRangeM = 2300.0;

    CityScene();
    ~CityScene();
    CityScene(const CityScene&) = delete;
    CityScene& operator=(const CityScene&) = delete;

    [[nodiscard]] osg::Group* node() const { return m_root.get(); }

    /// Another map; `city` may be null (a map without streets).
    void load(std::shared_ptr<const City> city, std::shared_ptr<const TerrainHeights> heights);

    /// Once per frame, before drawing: takes finished meshes and orders the next ones.
    void update(const GeoPoint& eye);

    /// Top of the building at a point, for the buildings now in the scene.
    [[nodiscard]] std::optional<double> roofHeight(const GeoPoint& point) const;

    [[nodiscard]] qsizetype meshCount() const { return m_parts.size(); }
    /// Whether every mesh in range is there.
    [[nodiscard]] bool isComplete() const { return m_complete; }

private:
    enum class Kind
    {
        Buildings,
        Trees,
    };
    struct Part
    {
        osg::ref_ptr<osg::Node> node; ///< null while it is made and for empty tiles
        City::TilePtr tile;
        bool ready = false;
    };
    struct Finished
    {
        int generation;
        Kind kind;
        TileId id;
        osg::ref_ptr<osg::Node> node;
        City::TilePtr tile;
    };

    void order(Kind kind, const TileId& id);
    void takeFinished();

    osg::ref_ptr<osg::Group> m_root;
    osg::ref_ptr<osg::Group> m_buildings;
    osg::ref_ptr<osg::Group> m_trees;
    std::shared_ptr<const City> m_city;
    std::shared_ptr<const TerrainHeights> m_heights;
    QHash<std::pair<int, TileId>, Part> m_parts;
    int m_ordered = 0; ///< meshes in the making
    int m_generation = 0;
    bool m_complete = false;
    std::mutex m_mutex;
    std::vector<Finished> m_finished; ///< guarded by m_mutex
    QThreadPool m_pool;
};

} // namespace TerraGlide
