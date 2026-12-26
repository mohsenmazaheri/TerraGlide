// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "VectorMapView.h"

namespace TerraGlide {

IMap2DView* createMap2DView(QWidget* parent)
{
    return new VectorMapView(parent);
}

} // namespace TerraGlide
