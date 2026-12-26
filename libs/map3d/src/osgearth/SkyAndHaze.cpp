// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/SkyAndHaze.h"

#include <osg/Depth>
#include <osg/Geode>
#include <osg/Geometry>
#include <osgEarth/GLUtils>
#include <osgEarth/Registry>
#include <osgEarth/ShaderGenerator>
#include <osgEarth/VirtualProgram>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

namespace TerraGlide {

namespace {

const osg::Vec3 Horizon(0.80F, 0.87F, 0.93F); // the same colour as in the haze shader
const osg::Vec3 Zenith(0.22F, 0.46F, 0.78F);

constexpr double DomeRadiusM = 2000.0;

const char* const HazeVertex = R"(
#version 330
out vec3 tg_haze_view;
void tg_haze_vs(inout vec4 vertex_view)
{
    tg_haze_view = vertex_view.xyz;
}
)";

const char* const HazeFragment = R"(
#version 330
in vec3 tg_haze_view;
void tg_haze_fs(inout vec4 color)
{
    float d = length(tg_haze_view) / 62000.0;
    float amount = 1.0 - exp(-pow(d, 1.25));
    vec3 clear = pow(clamp(color.rgb, 0.0, 1.0), vec3(0.93)) * 1.04;
    color.rgb = mix(clear, vec3(0.80, 0.87, 0.93), amount);
}
)";

osg::Vec4 skyColor(double elevation) // radians above the horizon
{
    const auto t = static_cast<float>(std::pow(std::clamp(elevation / (std::numbers::pi / 2.0), 0.0, 1.0), 0.55));
    return {Horizon * (1.0F - t) + Zenith * t, 1.0F};
}

} // namespace

osg::ref_ptr<osg::MatrixTransform> createSkyDome()
{
    constexpr int Rings = 24;
    constexpr int Sides = 36;
    osg::ref_ptr<osg::Vec3Array> vertices = new osg::Vec3Array();
    osg::ref_ptr<osg::Vec4Array> colors = new osg::Vec4Array();
    const auto add = [&](int ring, int side) {
        const double t = static_cast<double>(ring) / Rings;
        const double elevation = (-0.25 + 1.25 * t * t) * std::numbers::pi / 2.0; // finer near the horizon
        const double azimuth = 2.0 * std::numbers::pi * side / Sides;
        vertices->push_back(osg::Vec3(static_cast<float>(DomeRadiusM * std::cos(elevation) * std::sin(azimuth)),
                                      static_cast<float>(DomeRadiusM * std::cos(elevation) * std::cos(azimuth)),
                                      static_cast<float>(DomeRadiusM * std::sin(elevation))));
        colors->push_back(skyColor(elevation));
    };
    for (int ring = 0; ring < Rings; ++ring) {
        for (int side = 0; side < Sides; ++side) {
            for (const auto& [i, j] : {std::pair{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}})
                add(ring + i, side + j);
        }
    }
    osg::ref_ptr<osg::Geometry> geometry = new osg::Geometry();
    geometry->setUseDisplayList(false);
    geometry->setUseVertexBufferObjects(true);
    geometry->setVertexArray(vertices);
    geometry->setColorArray(colors, osg::Array::BIND_PER_VERTEX);
    geometry->addPrimitiveSet(new osg::DrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices->size())));

    osg::ref_ptr<osg::Geode> geode = new osg::Geode();
    geode->addDrawable(geometry);
    osg::ref_ptr<osg::MatrixTransform> dome = new osg::MatrixTransform();
    dome->addChild(geode);
    dome->setCullingActive(false);
    osg::StateSet* state = dome->getOrCreateStateSet();
    state->setRenderBinDetails(-10000, "RenderBin"); // first, behind everything
    state->setAttributeAndModes(new osg::Depth(osg::Depth::ALWAYS, 0.0, 1.0, false));
    state->setMode(GL_CULL_FACE, osg::StateAttribute::OFF);
    osgEarth::GLUtils::setLighting(state, osg::StateAttribute::OFF);
    osgEarth::Registry::shaderGenerator().run(dome.get());
    return dome;
}

void installHaze(osg::StateSet* terrain)
{
    osgEarth::VirtualProgram* program = osgEarth::VirtualProgram::getOrCreate(terrain);
    program->setFunction("tg_haze_vs", HazeVertex, osgEarth::VirtualProgram::LOCATION_VERTEX_VIEW);
    program->setFunction("tg_haze_fs", HazeFragment, osgEarth::VirtualProgram::LOCATION_FRAGMENT_LIGHTING);
}

} // namespace TerraGlide
