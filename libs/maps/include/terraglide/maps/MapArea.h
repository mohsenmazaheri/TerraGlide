// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoBounds.h"
#include "terraglide/geocore/GeoPoint.h"

#include <QHash>
#include <QString>

namespace TerraGlide {

/// A city or region somewhere on earth, found by its name.
struct MapArea
{
    QString name;                  ///< in the language of the search
    QString region;                ///< where it lies, e.g. "Isfahan Province, Iran"
    QHash<QString, QString> names; ///< by language code
    GeoPoint center;
    GeoBounds bounds; ///< of the whole place; may be larger than a map can be
};

/// How much around the middle of a place a map covers.
enum class MapSize
{
    Small,
    Medium,
    Large,
};

[[nodiscard]] double sideKm(MapSize size);
/// The square of that size around a point.
[[nodiscard]] GeoBounds boundsAround(const GeoPoint& center, MapSize size);
/// The smallest size that holds the place, or the largest one.
[[nodiscard]] MapSize sizeFor(const MapArea& area);

} // namespace TerraGlide
