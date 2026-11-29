// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "PlaceholderMap2DView.h"

namespace TerraGlide {

IMap2DView* createMap2DView(QWidget* parent)
{
    return new PlaceholderMap2DView(parent);
}

} // namespace TerraGlide
