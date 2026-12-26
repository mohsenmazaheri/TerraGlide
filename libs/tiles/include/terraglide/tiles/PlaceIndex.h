// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoPoint.h"
#include "terraglide/tiles/LabelText.h"

#include <QList>

namespace TerraGlide {

class MbtilesReader;

struct Place
{
    enum class Kind
    {
        City,
        Town,
        District,
        Peak,
    };

    GeoPoint position; ///< altitude 0: the ground height is not in the tiles
    LocalizedName name;
    Kind kind = Kind::District;
    int importance = 0; ///< larger = shown first
};

/// All towns, districts and peaks of a basemap, most important first, each place once.
class PlaceIndex
{
public:
    static QList<Place> read(const MbtilesReader& tiles);
};

} // namespace TerraGlide
