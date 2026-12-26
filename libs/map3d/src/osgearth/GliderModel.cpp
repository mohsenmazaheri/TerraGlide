// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/GliderModel.h"

#include <osg/Geode>
#include <osg/Geometry>
#include <osg/LineWidth>
#include <osg/MatrixTransform>
#include <osgEarth/GLUtils>
#include <osgEarth/Registry>
#include <osgEarth/ShaderGenerator>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numbers>

namespace TerraGlide {

namespace {

constexpr int Cells = 30;
constexpr int ChordSteps = 12;
constexpr double ArcRadius = 5.6;
constexpr double ArcHalfAngle = 1.02;  // radians; the wing spans about 11 m along the arc
constexpr double WingHeight = 1.6;     // centre of the arc above the pilot
constexpr double RootChord = 2.7;
constexpr double Thickness = 0.16;     // of the chord

const osg::Vec3 Sunlight = [] {
    osg::Vec3 v(-0.35F, 0.45F, 0.82F);
    v.normalize();
    return v;
}();

/// The terrain is drawn without lighting (the satellite image already contains the sun), so the model
/// carries its own shading in the vertex colours.
osg::Vec4 shaded(const osg::Vec4& color, const osg::Vec3& normal)
{
    const float light = 0.62F + 0.38F * std::max(0.0F, normal * Sunlight);
    return {color.r() * light, color.g() * light, color.b() * light, color.a()};
}

osg::Vec4 cellColor(int cell, bool top)
{
    const osg::Vec4 orange(0.97F, 0.36F, 0.12F, 1.0F);
    const osg::Vec4 yellow(1.0F, 0.77F, 0.16F, 1.0F);
    const osg::Vec4 white(0.97F, 0.96F, 0.93F, 1.0F);
    const osg::Vec4 blue(0.10F, 0.24F, 0.43F, 1.0F);
    const int fromTip = std::min(cell, Cells - 1 - cell);
    const osg::Vec4 color = fromTip < 3 ? blue : fromTip < 6 ? white : fromTip < 9 ? yellow : orange;
    return top ? color : osg::Vec4(color.r() * 0.82F, color.g() * 0.82F, color.b() * 0.82F, 1.0F);
}

struct Section
{
    osg::Vec3 origin; ///< quarter-chord point
    osg::Vec3 up;     ///< away from the pilot
    double chord;
};

/// The canopy cross-section at `t` from -1 (left tip) to +1 (right tip).
Section sectionAt(double t)
{
    const double angle = t * ArcHalfAngle;
    const osg::Vec3 up(static_cast<float>(std::sin(angle)), 0.0F, static_cast<float>(std::cos(angle)));
    const double chord = RootChord * std::sqrt(std::max(0.0, 1.0 - 0.86 * t * t));
    const osg::Vec3 origin = up * static_cast<float>(ArcRadius) + osg::Vec3(0.0F, static_cast<float>(-0.28 * t * t),
                                                                            static_cast<float>(WingHeight));
    return {origin, up, chord};
}

/// A point on the aerofoil: s runs 0 (leading edge) to 1 (trailing edge).
osg::Vec3 surfacePoint(const Section& section, double s, bool top, double bulge)
{
    const double profile = 2.6 * (std::sqrt(s) * 0.75 - 0.35 * s - 0.4 * s * s); // rounded nose, sharp tail
    const double height = section.chord * Thickness * profile * (top ? 1.0 + bulge : -0.28);
    return section.origin + osg::Vec3(0.0F, static_cast<float>(section.chord * (0.3 - s)), 0.0F) +
           section.up * static_cast<float>(height);
}

osg::ref_ptr<osg::Geometry> newGeometry(osg::Vec3Array* vertices, osg::Vec4Array* colors, GLenum mode)
{
    osg::ref_ptr<osg::Geometry> geometry = new osg::Geometry();
    geometry->setUseDisplayList(false);
    geometry->setUseVertexBufferObjects(true);
    geometry->setVertexArray(vertices);
    geometry->setColorArray(colors, osg::Array::BIND_PER_VERTEX);
    geometry->addPrimitiveSet(new osg::DrawArrays(mode, 0, static_cast<GLsizei>(vertices->size())));
    return geometry;
}

void addQuad(osg::Vec3Array* vertices, osg::Vec4Array* colors, const std::array<osg::Vec3, 4>& p,
             const osg::Vec4& color, const osg::Vec3& outwards)
{
    osg::Vec3 normal = (p[1] - p[0]) ^ (p[3] - p[0]);
    normal.normalize();
    if (normal * outwards < 0.0F)
        normal = -normal;
    const osg::Vec4 lit = shaded(color, normal);
    for (int i : {0, 1, 2, 0, 2, 3}) {
        vertices->push_back(p[static_cast<size_t>(i)]);
        colors->push_back(lit);
    }
}

osg::ref_ptr<osg::Geometry> createCanopy()
{
    osg::ref_ptr<osg::Vec3Array> vertices = new osg::Vec3Array();
    osg::ref_ptr<osg::Vec4Array> colors = new osg::Vec4Array();
    constexpr int Slices = 4; // per cell, so the inflated cells look round
    for (int cell = 0; cell < Cells; ++cell) {
        for (int slice = 0; slice < Slices; ++slice) {
            const auto edge = [&](int k) {
                const double within = static_cast<double>(k) / Slices;
                const double t = -1.0 + 2.0 * (cell + within) / Cells;
                return std::pair{sectionAt(t), 0.16 * std::sin(within * std::numbers::pi)};
            };
            const auto [left, leftBulge] = edge(slice);
            const auto [right, rightBulge] = edge(slice + 1);
            for (int step = 0; step < ChordSteps; ++step) {
                const double s0 = std::pow(static_cast<double>(step) / ChordSteps, 1.6); // finer at the nose
                const double s1 = std::pow(static_cast<double>(step + 1) / ChordSteps, 1.6);
                for (bool top : {true, false}) {
                    addQuad(vertices, colors,
                            {surfacePoint(left, s0, top, leftBulge), surfacePoint(right, s0, top, rightBulge),
                             surfacePoint(right, s1, top, rightBulge), surfacePoint(left, s1, top, leftBulge)},
                            cellColor(cell, top), top ? left.up : -left.up);
                }
            }
        }
    }
    return newGeometry(vertices, colors, GL_TRIANGLES);
}

osg::ref_ptr<osg::Geometry> createLines()
{
    osg::ref_ptr<osg::Vec3Array> vertices = new osg::Vec3Array();
    osg::ref_ptr<osg::Vec4Array> colors = new osg::Vec4Array();
    const osg::Vec4 color(0.20F, 0.22F, 0.27F, 1.0F);
    for (int i = 2; i < Cells; i += 3) {
        const double t = -1.0 + 2.0 * i / Cells;
        const Section section = sectionAt(t);
        const osg::Vec3 riser(t < 0.0 ? -0.24F : 0.24F, 0.0F, 0.55F);
        for (double s : {0.1, 0.62}) {
            vertices->push_back(riser);
            vertices->push_back(surfacePoint(section, s, false, 0.0));
        }
    }
    colors->assign(vertices->size(), color);
    osg::ref_ptr<osg::Geometry> lines = newGeometry(vertices, colors, GL_LINES);
    lines->getOrCreateStateSet()->setAttributeAndModes(new osg::LineWidth(1.0F));
    return lines;
}

void addEllipsoid(osg::Vec3Array* vertices, osg::Vec4Array* colors, const osg::Vec3& center, const osg::Vec3& radii,
                  const osg::Vec4& color)
{
    constexpr int Rings = 12;
    constexpr int Sides = 18;
    const auto normalAt = [](int ring, int side) {
        const double lat = std::numbers::pi * (static_cast<double>(ring) / Rings - 0.5);
        const double lon = 2.0 * std::numbers::pi * side / Sides;
        return osg::Vec3(static_cast<float>(std::cos(lat) * std::cos(lon)),
                         static_cast<float>(std::cos(lat) * std::sin(lon)), static_cast<float>(std::sin(lat)));
    };
    for (int ring = 0; ring < Rings; ++ring) {
        for (int side = 0; side < Sides; ++side) {
            for (const auto& [i, j] : {std::pair{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}}) {
                const osg::Vec3 n = normalAt(ring + i, side + j);
                vertices->push_back(center + osg::Vec3(n.x() * radii.x(), n.y() * radii.y(), n.z() * radii.z()));
                colors->push_back(shaded(color, n));
            }
        }
    }
}

osg::ref_ptr<osg::Geometry> createPilot()
{
    osg::ref_ptr<osg::Vec3Array> vertices = new osg::Vec3Array();
    osg::ref_ptr<osg::Vec4Array> colors = new osg::Vec4Array();
    const osg::Vec4 harness(0.13F, 0.19F, 0.30F, 1.0F);
    const osg::Vec4 suit(0.80F, 0.20F, 0.12F, 1.0F);
    const osg::Vec4 helmet(0.96F, 0.96F, 0.94F, 1.0F);
    const osg::Vec4 shoes(0.12F, 0.12F, 0.13F, 1.0F);
    addEllipsoid(vertices, colors, {0.0F, -0.12F, -0.18F}, {0.30F, 0.42F, 0.34F}, harness);
    addEllipsoid(vertices, colors, {0.0F, 0.02F, 0.16F}, {0.23F, 0.19F, 0.32F}, suit);
    addEllipsoid(vertices, colors, {0.0F, 0.06F, 0.58F}, {0.15F, 0.17F, 0.17F}, helmet);
    for (float side : {-1.0F, 1.0F}) {
        addEllipsoid(vertices, colors, {side * 0.12F, 0.52F, -0.26F}, {0.09F, 0.42F, 0.09F}, suit);
        addEllipsoid(vertices, colors, {side * 0.12F, 0.98F, -0.30F}, {0.08F, 0.14F, 0.08F}, shoes);
        addEllipsoid(vertices, colors, {side * 0.29F, 0.08F, 0.50F}, {0.06F, 0.08F, 0.30F}, suit);
    }
    return newGeometry(vertices, colors, GL_TRIANGLES);
}

} // namespace

osg::ref_ptr<osg::Group> createGliderModel()
{
    osg::ref_ptr<osg::Geode> geode = new osg::Geode();
    geode->addDrawable(createCanopy());
    geode->addDrawable(createLines());
    geode->addDrawable(createPilot());

    osg::ref_ptr<osg::Group> model = new osg::Group();
    model->addChild(geode);
    osgEarth::GLUtils::setLighting(model->getOrCreateStateSet(), osg::StateAttribute::OFF);
    model->getOrCreateStateSet()->setMode(GL_CULL_FACE, osg::StateAttribute::OFF);
    osgEarth::Registry::shaderGenerator().run(model.get());
    return model;
}

} // namespace TerraGlide
