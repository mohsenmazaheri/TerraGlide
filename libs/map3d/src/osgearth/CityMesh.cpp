// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/CityMesh.h"

#include "terraglide/tiles/WebMercator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <osg/Array>
#include <osg/PrimitiveSet>

namespace TerraGlide {

namespace {

constexpr double FloorM = 3.1;
constexpr double WindowM = 3.3;     ///< width of a wall per window
constexpr double FoundationM = 4.0; ///< walls reach into the ground, for slopes and coarse terrain
constexpr double GlassTowerM = 55.0;

// How the shader treats a surface, in the alpha of the vertex colour.
constexpr std::uint8_t Plain = 0;
constexpr std::uint8_t Windows = 255;
constexpr std::uint8_t Glass = 128;

const osg::Vec3 ToSun = [] { // matches GroundPainter::ShadowPerMetre
    osg::Vec3 v(0.40F, -0.66F, 1.0F);
    v.normalize();
    return v;
}();

struct Rgb
{
    float r;
    float g;
    float b;
};

Rgb fromArgb(std::uint32_t argb)
{
    return {static_cast<float>((argb >> 16) & 255) / 255.0F, static_cast<float>((argb >> 8) & 255) / 255.0F,
            static_cast<float>(argb & 255) / 255.0F};
}

Rgb scaled(const Rgb& c, double factor)
{
    const auto f = static_cast<float>(factor);
    return {c.r * f, c.g * f, c.b * f};
}

class Mesh
{
public:
    /// `detail`: windows along the wall, floors above the ground, metres above the ground.
    unsigned vertex(const osg::Vec3& at, const Rgb& color, std::uint8_t surface, const osg::Vec3& detail)
    {
        const auto byte = [](float v) {
            return static_cast<std::uint8_t>(std::clamp(v, 0.0F, 1.0F) * 255.0F + 0.5F);
        };
        m_vertices->push_back(at);
        m_colors->push_back(osg::Vec4ub(byte(color.r), byte(color.g), byte(color.b), surface));
        m_details->push_back(detail);
        return static_cast<unsigned>(m_vertices->size() - 1);
    }
    void triangle(unsigned a, unsigned b, unsigned c)
    {
        m_indices->push_back(a);
        m_indices->push_back(b);
        m_indices->push_back(c);
    }
    /// A flat triangle, lit by its own normal.
    void face(const osg::Vec3& a, const osg::Vec3& b, const osg::Vec3& c, const Rgb& color, float ground)
    {
        const Rgb lit = scaled(color, light((b - a) ^ (c - a)));
        const auto add = [&](const osg::Vec3& p) {
            return vertex(p, lit, Plain, {0.0F, 0.0F, p.z() - ground});
        };
        const unsigned first = add(a);
        const unsigned second = add(b);
        triangle(first, second, add(c));
    }
    static double light(osg::Vec3 normal)
    {
        normal.normalize();
        return 0.60 + 0.46 * static_cast<double>(std::max(0.0F, normal * ToSun)) + 0.06 * static_cast<double>(normal.z());
    }

    osg::ref_ptr<osg::Geometry> finish()
    {
        if (m_indices->empty())
            return nullptr;
        osg::ref_ptr<osg::Geometry> geometry = new osg::Geometry();
        geometry->setUseDisplayList(false);
        geometry->setUseVertexBufferObjects(true);
        geometry->setVertexArray(m_vertices);
        m_colors->setNormalize(true);
        geometry->setColorArray(m_colors, osg::Array::BIND_PER_VERTEX);
        geometry->setTexCoordArray(0, m_details);
        geometry->addPrimitiveSet(m_indices);
        geometry->getBound(); // computed here instead of while drawing
        return geometry;
    }

private:
    osg::ref_ptr<osg::Vec3Array> m_vertices = new osg::Vec3Array();
    osg::ref_ptr<osg::Vec4ubArray> m_colors = new osg::Vec4ubArray();
    osg::ref_ptr<osg::Vec3Array> m_details = new osg::Vec3Array();
    osg::ref_ptr<osg::DrawElementsUInt> m_indices = new osg::DrawElementsUInt(GL_TRIANGLES);
};

osg::Vec3 at(const QPointF& p, double z)
{
    return {static_cast<float>(p.x()), static_cast<float>(p.y()), static_cast<float>(z)};
}

/// Walls from `fromM` (0: from the foundation) up to `heightM` above the ground.
void addWalls(Mesh& mesh, const QPolygonF& ring, double ground, double fromM, double heightM, const Rgb& color,
              std::uint8_t surface)
{
    const double floors = std::max(1.0, std::round(heightM / FloorM));
    const double start = fromM > 0.0 ? fromM : -FoundationM;
    const auto below = static_cast<float>(fromM > 0.0 ? std::round(start / FloorM) : start / FloorM);
    for (qsizetype i = 0; i < ring.size(); ++i) {
        const QPointF& a = ring[i];
        const QPointF& b = ring[(i + 1) % ring.size()];
        const QPointF d = b - a;
        const double length = std::hypot(d.x(), d.y());
        if (length < 0.05)
            continue;
        const double light = Mesh::light({static_cast<float>(d.y()), static_cast<float>(-d.x()), 0.0F});
        const Rgb top = scaled(color, light);
        const Rgb bottom = scaled(color, light * 0.80); // less sky down in the street
        const auto windows =
            static_cast<float>(length < 2.2 ? 0.0 : std::max(1.0, std::round(length / WindowM)));
        const std::uint8_t kind = windows > 0.0F ? surface : Plain;
        const auto high = static_cast<float>(heightM);
        const auto low = static_cast<float>(start);
        const unsigned v0 = mesh.vertex(at(a, ground + start), bottom, kind, {0.0F, below, low});
        const unsigned v1 = mesh.vertex(at(b, ground + start), bottom, kind, {windows, below, low});
        const unsigned v2 =
            mesh.vertex(at(b, ground + heightM), top, kind, {windows, static_cast<float>(floors), high});
        const unsigned v3 =
            mesh.vertex(at(a, ground + heightM), top, kind, {0.0F, static_cast<float>(floors), high});
        mesh.triangle(v0, v1, v2);
        mesh.triangle(v0, v2, v3);
    }
}

/// The flat roof, or with `underside` the bottom of a part that stands out over the one below.
void addFlatRoof(Mesh& mesh, const CityBuilding& building, double ground, double heightM, const Rgb& color,
                 bool underside = false)
{
    const Rgb lit = scaled(color, Mesh::light({0.0F, 0.0F, underside ? -1.0F : 1.0F}));
    const osg::Vec3 detail(0.0F, 0.0F, static_cast<float>(heightM));
    unsigned first = 0;
    bool any = false;
    const auto add = [&](const QPolygonF& ring) {
        for (const QPointF& p : ring) {
            const unsigned index = mesh.vertex(at(p, ground + heightM), lit, Plain, detail);
            if (!any)
                first = index;
            any = true;
        }
    };
    const QList<int> triangles = triangulate(building.outline, building.holes);
    add(building.outline);
    for (const QPolygonF& hole : building.holes)
        add(hole);
    for (qsizetype i = 0; i + 2 < triangles.size(); i += 3)
        mesh.triangle(first + static_cast<unsigned>(triangles[i]),
                      first + static_cast<unsigned>(triangles[i + (underside ? 2 : 1)]),
                      first + static_cast<unsigned>(triangles[i + (underside ? 1 : 2)]));
}

/// Stair heads, tanks and machines that make a flat roof look like a roof.
void addRoofDetails(Mesh& mesh, const CityBuilding& building, double ground, CityRandom& random,
                    const Rgb& wall)
{
    const int count =
        std::clamp(static_cast<int>(building.box.width() * building.box.height() / 260.0), 1, 5);
    for (int i = 0; i < count; ++i) {
        const double w = random.real(1.6, 4.2);
        const double d = random.real(1.6, 3.4);
        const double h = random.real(1.2, 2.9);
        const QPointF middle(random.real(building.box.left(), building.box.right()),
                             random.real(building.box.top(), building.box.bottom()));
        const QPolygonF base{middle + QPointF(-w / 2, -d / 2), middle + QPointF(w / 2, -d / 2),
                             middle + QPointF(w / 2, d / 2), middle + QPointF(-w / 2, d / 2)};
        const bool inside = std::all_of(base.begin(), base.end(), [&](const QPointF& p) {
            return building.outline.containsPoint(p, Qt::OddEvenFill) &&
                   std::none_of(building.holes.begin(), building.holes.end(), [&](const QPolygonF& hole) {
                       return hole.containsPoint(p, Qt::OddEvenFill);
                   });
        });
        if (!inside)
            continue;
        const Rgb color = random.real() < 0.5 ? scaled(wall, 0.95) : Rgb{0.74F, 0.75F, 0.76F};
        const double low = ground + building.heightM;
        const auto groundF = static_cast<float>(ground);
        for (int k = 0; k < 4; ++k) {
            const QPointF& a = base[k];
            const QPointF& b = base[(k + 1) % 4];
            mesh.face(at(a, low), at(b, low), at(b, low + h), color, groundF);
            mesh.face(at(a, low), at(b, low + h), at(a, low + h), color, groundF);
        }
        mesh.face(at(base[0], low + h), at(base[1], low + h), at(base[2], low + h), color, groundF);
        mesh.face(at(base[0], low + h), at(base[2], low + h), at(base[3], low + h), color, groundF);
    }
}

/// A hipped roof for a house with four corners.
void addHippedRoof(Mesh& mesh, const CityBuilding& building, double ground, const Rgb& color)
{
    QPolygonF base = building.outline;
    const auto length = [&](int i) { return QLineF(base[i], base[(i + 1) % 4]).length(); };
    if (length(0) + length(2) < length(1) + length(3)) // corner 0 to 1 becomes the long side
        base = QPolygonF{base[1], base[2], base[3], base[0]};
    const double width = (length(1) + length(3)) / 2.0;
    const double along = (length(0) + length(2)) / 2.0;
    const QPointF start = (base[0] + base[3]) / 2.0;
    const QPointF end = (base[1] + base[2]) / 2.0;
    const double inset = std::min(0.5 * width / std::max(along, 0.1), 0.5);
    const double eaves = ground + building.heightM;
    const double ridge = eaves + std::clamp(width * 0.28, 0.8, 3.2);
    const osg::Vec3 r0 = at(start + (end - start) * inset, ridge);
    const osg::Vec3 r1 = at(end + (start - end) * inset, ridge);
    std::array<osg::Vec3, 4> c;
    for (int i = 0; i < 4; ++i) // slightly wider than the walls
        c[static_cast<size_t>(i)] = at(base[i] + (base[i] - building.box.center()) * 0.05, eaves - 0.15);
    const auto groundF = static_cast<float>(ground);
    mesh.face(c[0], c[1], r1, color, groundF);
    mesh.face(c[0], r1, r0, color, groundF);
    mesh.face(c[1], c[2], r1, color, groundF);
    mesh.face(c[2], c[3], r0, color, groundF);
    mesh.face(c[2], r0, r1, color, groundF);
    mesh.face(c[3], c[0], r0, color, groundF);
}

bool isConvexQuad(const QPolygonF& ring)
{
    if (ring.size() != 4)
        return false;
    for (int i = 0; i < 4; ++i) {
        const QPointF a = ring[(i + 1) % 4] - ring[i];
        const QPointF b = ring[(i + 2) % 4] - ring[(i + 1) % 4];
        if (a.x() * b.y() - a.y() * b.x() <= 0.35 * std::hypot(a.x(), a.y()) * std::hypot(b.x(), b.y()))
            return false;
    }
    return true;
}

} // namespace

GeoPoint CityMesh::toGeo(const CityTile& tile, const QPointF& metres)
{
    const double count = std::exp2(CityTile::Zoom);
    return WebMercator::fromWorld({(tile.id.x + 0.5 + metres.x() / tile.sizeM.width()) / count,
                                   (tile.id.y + 0.5 - metres.y() / tile.sizeM.height()) / count});
}

GeoPoint CityMesh::origin(const CityTile& tile)
{
    return toGeo(tile, {0.0, 0.0});
}

std::optional<double> CityMesh::baseHeight(const CityTile& tile, const CityBuilding& building,
                                           const TerrainHeights& heights)
{
    std::optional<double> lowest;
    const qsizetype step = std::max<qsizetype>(1, building.outline.size() / 6);
    for (qsizetype i = 0; i < building.outline.size(); i += step) {
        const auto height = heights.at(toGeo(tile, building.outline[i]));
        if (height && (!lowest || *height < *lowest))
            lowest = height;
    }
    return lowest;
}

osg::ref_ptr<osg::Geometry> CityMesh::buildings(const CityTile& tile, const CityStyle& style,
                                                const TerrainHeights& heights)
{
    static constexpr std::array<Rgb, 5> FlatRoofs{Rgb{0.66F, 0.64F, 0.61F}, Rgb{0.58F, 0.57F, 0.56F},
                                                  Rgb{0.72F, 0.69F, 0.64F}, Rgb{0.50F, 0.50F, 0.51F},
                                                  Rgb{0.63F, 0.58F, 0.53F}};
    static constexpr std::array<Rgb, 6> PitchedRoofs{Rgb{0.60F, 0.30F, 0.22F}, Rgb{0.66F, 0.38F, 0.28F},
                                                     Rgb{0.50F, 0.33F, 0.27F}, Rgb{0.56F, 0.57F, 0.59F},
                                                     Rgb{0.45F, 0.52F, 0.50F}, Rgb{0.64F, 0.61F, 0.56F}};
    static constexpr Rgb Concrete{0.80F, 0.79F, 0.76F};
    Mesh mesh;
    for (const CityBuilding& building : tile.buildings) {
        const auto ground = baseHeight(tile, building, heights);
        if (!ground)
            continue;
        CityRandom random(building.seed ^ 0x5BD1E995U);
        const Rgb painted =
            scaled(fromArgb(style.walls[random.integer(0, static_cast<int>(style.walls.size()) - 1)]),
                   random.real(0.90, 1.06));
        const Rgb wall = building.bareShaft ? Concrete : painted;
        const bool tower = building.heightM > GlassTowerM && (random.real() < 0.6 || building.fromM > GlassTowerM);
        const bool blank = building.bareShaft || building.heightM - building.fromM < 2.7;
        const std::uint8_t surface = blank ? Plain : tower ? Glass : Windows;
        addWalls(mesh, building.outline, *ground, building.fromM, building.heightM, wall, surface);
        for (const QPolygonF& hole : building.holes)
            addWalls(mesh, hole, *ground, building.fromM, building.heightM, wall, surface);
        if (building.fromM > 0.0)
            addFlatRoof(mesh, building, *ground, building.fromM, wall, true);

        const double area = building.box.width() * building.box.height();
        if (building.holes.isEmpty() && building.heightM < 11.0 && area < 420.0 && area > 40.0 &&
            isConvexQuad(building.outline) && random.real() < style.pitchedRoofs) {
            addHippedRoof(mesh, building, *ground, PitchedRoofs[static_cast<size_t>(random.integer(0, 5))]);
            continue;
        }
        const Rgb roof =
            scaled(FlatRoofs[static_cast<size_t>(random.integer(0, 4))], random.real(0.92, 1.12));
        addFlatRoof(mesh, building, *ground, building.heightM, roof);
        if (building.heightM > 8.0 && area > 90.0 && building.fromM == 0.0 && !building.bareShaft)
            addRoofDetails(mesh, building, *ground, random, wall);
    }
    return mesh.finish();
}

osg::ref_ptr<osg::Geometry> CityMesh::trees(const CityTile& tile, const TerrainHeights& heights)
{
    constexpr int Sides = 6;
    static constexpr std::array<Rgb, 5> Greens{Rgb{0.33F, 0.44F, 0.20F}, Rgb{0.27F, 0.39F, 0.19F},
                                               Rgb{0.40F, 0.49F, 0.24F}, Rgb{0.24F, 0.35F, 0.21F},
                                               Rgb{0.46F, 0.50F, 0.25F}};
    Mesh mesh;
    for (const CityTree& tree : tile.trees) {
        const auto ground = heights.at(toGeo(tile, tree.at));
        if (!ground)
            continue;
        CityRandom random(tree.seed);
        const Rgb green = scaled(Greens[static_cast<size_t>(random.integer(0, 4))], random.real(0.85, 1.15));
        const bool poplar = random.real() < 0.14; // slim and tall
        const double height = tree.heightM * (poplar ? 1.5 : 1.0);
        const double radius = tree.heightM * (poplar ? 0.15 : random.real(0.27, 0.36));
        const double turn = random.real(0.0, 1.0);
        const auto point = [&](double share, double wide, double angle, double shade) {
            const osg::Vec3 p =
                at(tree.at + QPointF(std::cos(angle), std::sin(angle)) * wide, *ground + height * share);
            const double sun = std::max(0.0, std::cos(angle - std::atan2(-0.66, 0.40)));
            return mesh.vertex(p, scaled(green, shade * (0.82 + 0.30 * sun)), Plain,
                               {0.0F, 0.0F, static_cast<float>(height * share)});
        };
        const unsigned bottom = point(0.12, 0.0, 0.0, 0.45);
        std::array<std::array<unsigned, Sides>, 2> rings{};
        for (int ring = 0; ring < 2; ++ring) {
            for (int side = 0; side < Sides; ++side) {
                const double angle = (side + turn + ring * 0.5) * 2.0 * std::numbers::pi / Sides;
                rings[static_cast<size_t>(ring)][static_cast<size_t>(side)] = point(
                    ring == 0 ? 0.38 : 0.72, radius * (ring == 0 ? 1.0 : 0.78) * random.real(0.85, 1.12),
                    angle, ring == 0 ? 0.72 : 1.02);
            }
        }
        const unsigned top = point(1.0, 0.0, 0.0, 1.22);
        for (size_t side = 0; side < Sides; ++side) {
            const size_t next = (side + 1) % Sides;
            mesh.triangle(bottom, rings[0][next], rings[0][side]);
            mesh.triangle(rings[0][side], rings[0][next], rings[1][side]);
            mesh.triangle(rings[0][next], rings[1][next], rings[1][side]);
            mesh.triangle(rings[1][side], rings[1][next], top);
        }
    }
    return mesh.finish();
}

} // namespace TerraGlide
