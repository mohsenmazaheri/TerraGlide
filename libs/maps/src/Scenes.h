// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoBounds.h"

#include <QDate>
#include <QJsonArray>
#include <QList>
#include <QPolygonF>
#include <QUrl>

namespace TerraGlide {

/// One Sentinel-2 image of about 110 x 110 km.
struct Scene
{
    QUrl image; ///< cloud-optimised GeoTIFF, true colour, 10 m
    quint64 bytes = 0;
    QDate date;
    double cloudPercent = 0.0;
    double snowPercent = 0.0;
    QPolygonF footprint; ///< longitude, latitude: the part with data
};

/// Reads the "features" of a STAC answer; images without what we need are left out.
QList<Scene> scenesFrom(const QJsonArray& features);

struct SceneChoice
{
    QList<Scene> scenes;  ///< the most important one last, as gdalwarp draws it on top
    double covered = 0.0; ///< share of the region, 0 to 1
    double cityCovered = 0.0;
};
/// The few images that show the region, and above all the city, with the least clouds and snow.
SceneChoice chooseScenes(const QList<Scene>& scenes, const GeoBounds& city, const GeoBounds& region);

/// Bytes read from the images to draw the city at 10 m and the region at 60 m.
quint64 imageBytes(const QList<Scene>& scenes, const GeoBounds& city, const GeoBounds& region);

} // namespace TerraGlide
