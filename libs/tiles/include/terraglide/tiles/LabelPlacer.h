// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QList>
#include <QRectF>

namespace TerraGlide {

/// Greedy label placement: a label is accepted when it does not touch one accepted before, so callers
/// offer the most important labels first.
class LabelPlacer
{
public:
    explicit LabelPlacer(const QRectF& area) : m_area(area) {}

    /// Reserves `box` (grown by `margin`) and returns true if it is free and inside the area.
    bool place(const QRectF& box, double margin = 4.0);

private:
    QRectF m_area;
    QList<QRectF> m_taken;
};

} // namespace TerraGlide
