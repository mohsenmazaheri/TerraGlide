// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoPoint.h"

#include <QPointF>

namespace TerraGlide::WebMercator {

/// Position in the square web-mercator world, both axes in [0, 1), y growing southwards.
QPointF toWorld(double latitudeDeg, double longitudeDeg);
GeoPoint fromWorld(const QPointF& world);

/// Metres on the ground per world unit at a latitude (one world unit = the whole earth's width).
double metresPerWorldUnit(double latitudeDeg);

} // namespace TerraGlide::WebMercator
