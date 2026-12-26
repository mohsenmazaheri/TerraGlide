// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/CityScene.h"

#include "osgearth/CityMesh.h"
#include "osgearth/SkyAndHaze.h"
#include "terraglide/geocore/Geodesy.h"
#include "terraglide/tiles/WebMercator.h"

#include <algorithm>
#include <cmath>
#include <osg/CullFace>
#include <osg/MatrixTransform>
#include <osg/Uniform>
#include <osgEarth/GeoData>
#include <osgEarth/VirtualProgram>

namespace TerraGlide {

namespace {

constexpr int MeshesAtOnce = 6;
constexpr double KeepFactor = 1.25; ///< a mesh leaves the scene this much farther out than it came in

/// Lets everything near the end of the range sink into the ground.
const char* const CityVertexModel = R"(
#version 330 compatibility
out vec3 tg_detail;
out float tg_surface;
vec4 vp_Color;
void tg_city_vs(inout vec4 vertex)
{
    tg_detail = gl_MultiTexCoord0.xyz;
    tg_surface = vp_Color.a;
}
)";

const char* const CityVertexView = R"(
#version 330 compatibility
uniform vec2 tg_city_range;
out vec3 tg_detail;
void tg_city_view_vs(inout vec4 vertex)
{
    float full = 1.0 - smoothstep(tg_city_range.x, tg_city_range.y, length(vertex.xyz));
    vec3 up = normalize(mat3(gl_ModelViewMatrix) * vec3(0.0, 0.0, 1.0));
    vertex.xyz -= up * (max(tg_detail.z, 0.0) + 2.0) * (1.0 - full);
}
)";

/// Windows are drawn by the shader: no textures, sharp from near and calm from far away.
const char* const CityFragment = R"(
#version 330 compatibility
in vec3 tg_detail;
in float tg_surface;
float tg_hash(vec2 p)
{
    return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}
float tg_box(float v, float low, float high, float soft)
{
    return smoothstep(low - soft, low + soft, v) - smoothstep(high - soft, high + soft, v);
}
void tg_city_fs(inout vec4 color)
{
    if (tg_surface > 0.25 && tg_detail.y > 0.0) {
        bool glass = tg_surface < 0.75;
        vec2 size = fwidth(tg_detail.xy);
        vec2 cell = floor(tg_detail.xy);
        vec2 at = fract(tg_detail.xy);
        vec2 soft = clamp(size * 0.7, 0.01, 0.5);
        float window = glass ? tg_box(at.x, 0.06, 0.94, soft.x) * tg_box(at.y, 0.12, 0.95, soft.y)
                             : tg_box(at.x, 0.24, 0.76, soft.x) * tg_box(at.y, 0.30, 0.80, soft.y);
        float average = glass ? 0.73 : 0.26;
        window = mix(window, average, smoothstep(0.35, 0.9, max(size.x, size.y)));
        float pick = tg_hash(cell + floor(color.rg * 97.0));
        vec3 pane = mix(vec3(0.16, 0.20, 0.25), vec3(0.42, 0.52, 0.60), glass ? 0.45 + 0.4 * pick : pick * pick);
        color.rgb = mix(color.rgb, pane, window * 0.86);
        color.rgb *= 1.0 - 0.10 * tg_box(at.y, 0.0, 0.07, soft.y) * step(size.y, 0.5); // floor edges
    }
    color.a = 1.0;
}
)";

osg::ref_ptr<osg::Node> placed(const osg::ref_ptr<osg::Geometry>& geometry, const CityTile& tile)
{
    if (!geometry)
        return nullptr;
    const GeoPoint origin = CityMesh::origin(tile);
    osg::Matrixd toWorld;
    osgEarth::GeoPoint(osgEarth::SpatialReference::get("wgs84"), origin.longitudeDeg, origin.latitudeDeg, 0.0,
                       osgEarth::ALTMODE_ABSOLUTE)
        .createLocalToWorld(toWorld);
    osg::ref_ptr<osg::MatrixTransform> node = new osg::MatrixTransform(toWorld);
    node->addChild(geometry);
    return node;
}

} // namespace

CityScene::CityScene() : m_root(new osg::Group()), m_buildings(new osg::Group()), m_trees(new osg::Group())
{
    m_root->addChild(m_buildings);
    m_root->addChild(m_trees);
    osg::StateSet* state = m_root->getOrCreateStateSet();
    osgEarth::VirtualProgram* program = osgEarth::VirtualProgram::getOrCreate(state);
    program->setName("TerraGlide city");
    program->setFunction("tg_city_vs", CityVertexModel, osgEarth::VirtualProgram::LOCATION_VERTEX_MODEL);
    program->setFunction("tg_city_view_vs", CityVertexView, osgEarth::VirtualProgram::LOCATION_VERTEX_VIEW,
                         0.5F);
    program->setFunction("tg_city_fs", CityFragment, osgEarth::VirtualProgram::LOCATION_FRAGMENT_COLORING);
    installHaze(state);
    state->setMode(GL_BLEND, osg::StateAttribute::OFF);
    state->setAttributeAndModes(new osg::CullFace(osg::CullFace::BACK));
    const auto range = [](osg::Group* group, double metres) {
        group->getOrCreateStateSet()->addUniform(
            new osg::Uniform("tg_city_range", osg::Vec2(static_cast<float>(metres * 0.80),
                                                        static_cast<float>(metres * 0.98))));
    };
    range(m_buildings, BuildingRangeM);
    range(m_trees, TreeRangeM);
    m_pool.setMaxThreadCount(std::clamp(QThread::idealThreadCount() / 3, 1, 4));
}

CityScene::~CityScene()
{
    m_pool.clear();
    m_pool.waitForDone();
}

void CityScene::load(std::shared_ptr<const City> city, std::shared_ptr<const TerrainHeights> heights)
{
    m_pool.clear();
    m_pool.waitForDone(); // at most a few meshes of a few milliseconds
    ++m_generation;
    m_finished.clear();
    m_ordered = 0;
    m_complete = false;
    m_parts.clear();
    m_buildings->removeChildren(0, m_buildings->getNumChildren());
    m_trees->removeChildren(0, m_trees->getNumChildren());
    m_city = std::move(city);
    m_heights = std::move(heights);
}

void CityScene::order(Kind kind, const TileId& id)
{
    m_parts.insert({static_cast<int>(kind), id}, {});
    ++m_ordered;
    m_pool.start([this, kind, id, city = m_city, heights = m_heights, generation = m_generation] {
        Finished result{generation, kind, id, nullptr, city->tile(id.x, id.y)};
        if (result.tile)
            result.node =
                placed(kind == Kind::Buildings ? CityMesh::buildings(*result.tile, city->style(), *heights)
                                               : CityMesh::trees(*result.tile, *heights),
                       *result.tile);
        const std::scoped_lock lock(m_mutex);
        m_finished.push_back(std::move(result));
    });
}

void CityScene::takeFinished()
{
    std::vector<Finished> finished;
    {
        const std::scoped_lock lock(m_mutex);
        finished.swap(m_finished);
    }
    for (Finished& result : finished) {
        if (result.generation != m_generation)
            continue;
        --m_ordered;
        const auto part = m_parts.find({static_cast<int>(result.kind), result.id});
        if (part == m_parts.end())
            continue; // out of range again
        part->ready = true;
        part->tile = result.tile;
        part->node = result.node;
        if (result.node)
            (result.kind == Kind::Buildings ? m_buildings : m_trees)->addChild(result.node);
    }
}

void CityScene::update(const GeoPoint& eye)
{
    if (!m_city)
        return;
    takeFinished();
    const double count = std::exp2(CityTile::Zoom);
    const QPointF here = WebMercator::toWorld(eye.latitudeDeg, eye.longitudeDeg) * count;
    const double tileM = WebMercator::metresPerWorldUnit(eye.latitudeDeg) / count;
    const double above = std::max(0.0, eye.altitudeM - m_heights->at(eye).value_or(eye.altitudeM));
    const auto distance = [&](const TileId& id) { // to the nearest point of the tile
        const double dx = std::max({id.x - here.x(), here.x() - id.x - 1.0, 0.0});
        const double dy = std::max({id.y - here.y(), here.y() - id.y - 1.0, 0.0});
        return std::hypot(std::hypot(dx, dy) * tileM, above);
    };
    const auto rangeOf = [](int kind) {
        return kind == static_cast<int>(Kind::Buildings) ? BuildingRangeM : TreeRangeM;
    };

    for (auto it = m_parts.begin(); it != m_parts.end();) {
        if (distance(it.key().second) > rangeOf(it.key().first) * KeepFactor) {
            if (it->node)
                (it.key().first == static_cast<int>(Kind::Buildings) ? m_buildings : m_trees)
                    ->removeChild(it->node);
            it = m_parts.erase(it);
        } else {
            ++it;
        }
    }

    struct Wanted
    {
        double distance;
        Kind kind;
        TileId id;
    };
    std::vector<Wanted> wanted;
    const int reach = static_cast<int>(std::ceil(BuildingRangeM / tileM));
    const int cx = static_cast<int>(std::floor(here.x()));
    const int cy = static_cast<int>(std::floor(here.y()));
    for (int y = cy - reach; y <= cy + reach; ++y) {
        for (int x = cx - reach; x <= cx + reach; ++x) {
            const TileId id{CityTile::Zoom, x, y};
            const double far = distance(id);
            for (const Kind kind : {Kind::Buildings, Kind::Trees}) {
                if (far < rangeOf(static_cast<int>(kind)) && m_city->contains(x, y) &&
                    !m_parts.contains({static_cast<int>(kind), id}))
                    wanted.push_back({far + (kind == Kind::Trees ? 400.0 : 0.0), kind, id});
            }
        }
    }
    m_complete = wanted.empty() && m_ordered == 0;
    const auto places = static_cast<size_t>(std::max(0, MeshesAtOnce - m_ordered));
    const size_t now = std::min(places, wanted.size());
    std::partial_sort(wanted.begin(), wanted.begin() + static_cast<std::ptrdiff_t>(now), wanted.end(),
                      [](const Wanted& a, const Wanted& b) { return a.distance < b.distance; });
    for (size_t i = 0; i < now; ++i)
        order(wanted[i].kind, wanted[i].id);
}

std::optional<double> CityScene::roofHeight(const GeoPoint& point) const
{
    const double count = std::exp2(CityTile::Zoom);
    const QPointF world = WebMercator::toWorld(point.latitudeDeg, point.longitudeDeg) * count;
    const TileId id{CityTile::Zoom, static_cast<int>(std::floor(world.x())),
                    static_cast<int>(std::floor(world.y()))};
    const auto part = m_parts.constFind({static_cast<int>(Kind::Buildings), id});
    if (part == m_parts.constEnd() || !part->tile)
        return std::nullopt;
    const CityTile& tile = *part->tile;
    const QPointF metres((world.x() - id.x - 0.5) * tile.sizeM.width(),
                         (id.y + 0.5 - world.y()) * tile.sizeM.height());
    const CityBuilding* building = tile.buildingAt(metres);
    if (!building)
        return std::nullopt;
    const auto base = CityMesh::baseHeight(tile, *building, *m_heights);
    return base ? std::optional(*base + building->heightM) : std::nullopt;
}

} // namespace TerraGlide
