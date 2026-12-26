// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/tiles/PlaceIndex.h"

#include "terraglide/tiles/MbtilesReader.h"
#include "terraglide/tiles/VectorTile.h"
#include "terraglide/tiles/WebMercator.h"

#include <QSet>

#include <algorithm>

namespace TerraGlide {

namespace {

constexpr int IndexZoom = 13; // the first zoom with neighbourhoods and peaks, still few tiles

std::optional<Place> placeFrom(const TileFeature& feature, const QString& layer)
{
    if (feature.type != GeometryType::Point || feature.parts.isEmpty() || feature.parts.first().isEmpty())
        return std::nullopt;
    Place place;
    place.name = LocalizedName::fromTags(feature.tags);
    // Tehran's municipal sub-districts are only numbered ("district 1" ... in every district).
    if (place.name.isEmpty() || place.name.local.startsWith(QStringLiteral("ناحیه ")))
        return std::nullopt;

    const QString kind = feature.tag("kind");
    const QString detail = feature.tag("kind_detail");
    if (layer == QLatin1String("pois")) {
        if (kind != QLatin1String("peak"))
            return std::nullopt;
        place.kind = Place::Kind::Peak;
        place.importance = 300;
        return place;
    }
    const int rank = feature.tags.value(QStringLiteral("population_rank")).toInt();
    if (kind == QLatin1String("locality")) {
        if (detail == QLatin1String("city")) {
            place.kind = Place::Kind::City;
            place.importance = 1000 + rank * 10;
        } else if (detail == QLatin1String("town")) {
            place.kind = Place::Kind::Town;
            place.importance = 400 + rank * 10;
        } else { // villages, hamlets and other named places
            place.importance = 150;
        }
        return place;
    }
    if (kind == QLatin1String("neighbourhood") || kind == QLatin1String("macrohood")) {
        place.kind = Place::Kind::District;
        place.importance = kind == QLatin1String("macrohood") ? 200 : 100;
        return place;
    }
    return std::nullopt;
}

} // namespace

QList<Place> PlaceIndex::read(const MbtilesReader& tiles)
{
    QList<Place> places;
    if (!tiles.isOpen() || !tiles.bounds())
        return places;
    const int zoom = std::clamp(IndexZoom, tiles.minimumZoom(), tiles.maximumZoom());
    const double count = 1 << zoom;
    const QPointF topLeft = WebMercator::toWorld(tiles.bounds()->north, tiles.bounds()->west) * count;
    const QPointF bottomRight = WebMercator::toWorld(tiles.bounds()->south, tiles.bounds()->east) * count;

    QSet<QString> seen; // tiles repeat the labels near their edges
    for (int x = static_cast<int>(topLeft.x()); x <= static_cast<int>(bottomRight.x()); ++x) {
        for (int y = static_cast<int>(topLeft.y()); y <= static_cast<int>(bottomRight.y()); ++y) {
            const auto tile = VectorTile::decode(tiles.tile(zoom, x, y),
                                                 {QStringLiteral("places"), QStringLiteral("pois")});
            if (!tile)
                continue;
            for (const TileLayer& layer : tile->layers()) {
                for (const TileFeature& feature : layer.features) {
                    auto place = placeFrom(feature, layer.name);
                    if (!place)
                        continue;
                    const QPointF at = feature.parts.first().first();
                    if (at.x() < 0.0 || at.x() >= 1.0 || at.y() < 0.0 || at.y() >= 1.0)
                        continue; // belongs to the neighbouring tile
                    place->position = WebMercator::fromWorld((at + QPointF(x, y)) / count);
                    const QString key = QStringLiteral("%1|%2|%3")
                                            .arg(place->name.local)
                                            .arg(place->position.latitudeDeg, 0, 'f', 2)
                                            .arg(place->position.longitudeDeg, 0, 'f', 2);
                    if (seen.contains(key))
                        continue;
                    seen.insert(key);
                    places.append(*place);
                }
            }
        }
    }
    std::stable_sort(places.begin(), places.end(),
                     [](const Place& a, const Place& b) { return a.importance > b.importance; });
    return places;
}

} // namespace TerraGlide
