// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QtCore/qhashfunctions.h>

namespace TerraGlide {

/// A web-mercator tile in XYZ numbering (y from the north).
struct TileId
{
    int zoom = 0;
    int x = 0;
    int y = 0;

    friend bool operator==(const TileId&, const TileId&) = default;
    friend size_t qHash(const TileId& id, size_t seed = 0) { return qHashMulti(seed, id.zoom, id.x, id.y); }
};

} // namespace TerraGlide
