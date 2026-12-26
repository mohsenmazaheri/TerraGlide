// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QImage>
#include <QPointF>
#include <QRectF>

namespace TerraGlide {

class City;

/// Paints the ground of the city from above, sharper than any free satellite image: streets with lanes and
/// cars, parks, water and the shadows of houses and trees. The rest stays transparent, so the satellite
/// image shows through. Safe to call from any thread.
class GroundPainter
{
public:
    /// The ground offset of a shadow per metre of height; the sun stands in the south-southeast.
    static constexpr QPointF ShadowPerMetre{-0.40, 0.66};

    /// `world` is a rectangle in the web-mercator square [0, 1]; the image has the north at the top.
    static QImage paint(const City& city, const QRectF& world, int pixels);
};

} // namespace TerraGlide
