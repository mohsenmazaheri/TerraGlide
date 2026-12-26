// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <osg/MatrixTransform>
#include <osg/StateSet>
#include <osg/ref_ptr>

namespace TerraGlide {

/// The blue sky: a dome around the camera, light at the horizon and darker towards the zenith. Move it
/// with the camera (its z axis must point up).
[[nodiscard]] osg::ref_ptr<osg::MatrixTransform> createSkyDome();

/// Fades distant terrain into the colour of the horizon, so mountains get depth and the edge of the map
/// data disappears.
void installHaze(osg::StateSet* terrain);

} // namespace TerraGlide
