// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/tiles/LabelPlacer.h"

#include <algorithm>

namespace TerraGlide {

bool LabelPlacer::place(const QRectF& box, double margin)
{
    if (!m_area.contains(box))
        return false;
    const QRectF grown = box.adjusted(-margin, -margin, margin, margin);
    if (std::any_of(m_taken.cbegin(), m_taken.cend(), [&](const QRectF& taken) { return taken.intersects(grown); }))
        return false;
    m_taken.append(grown);
    return true;
}

} // namespace TerraGlide
