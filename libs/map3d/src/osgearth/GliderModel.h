// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <osg/Group>
#include <osg/ref_ptr>

namespace TerraGlide {

/// A paraglider built from code: curved canopy with coloured cells, lines, harness and pilot. The pilot
/// is at the origin, +y is forward, +z is up, units are metres.
[[nodiscard]] osg::ref_ptr<osg::Group> createGliderModel();

} // namespace TerraGlide
