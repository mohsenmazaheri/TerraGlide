// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "PlaceholderMapRenderer.h"

namespace TerraGlide {

IMapRenderer* createMapRenderer(QWidget* parent)
{
    return new PlaceholderMapRenderer(parent);
}

} // namespace TerraGlide
