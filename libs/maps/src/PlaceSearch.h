// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/maps/MapArea.h"

#include <QByteArray>
#include <QList>

namespace TerraGlide {

class Http;

/// Finds cities and regions by name, in any language and with small typing mistakes: Photon searches,
/// Nominatim adds the names in our three languages. Both use OpenStreetMap.
QList<MapArea> findPlaces(Http& http, const QString& text, const QString& language, int most);

namespace PlaceSearch {

struct Found
{
    QString osmId; ///< e.g. "R6566419"
    MapArea area;
};
/// Reads a Photon answer; keeps only settlements and regions, every place once.
QList<Found> readPhoton(const QByteArray& json);
/// Adds the names of a Nominatim "lookup" answer.
void addNames(QList<Found>& found, const QByteArray& json, const QString& language);

} // namespace PlaceSearch

} // namespace TerraGlide
