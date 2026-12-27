// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "PlaceSearch.h"

#include "Http.h"

#include <algorithm>
#include <cmath>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrlQuery>

namespace TerraGlide {

namespace {

constexpr double SamePlaceDeg = 0.03;

QString joined(QStringList parts, const QString& name, const QString& comma = QStringLiteral(", "))
{
    parts.removeAll(QString());
    parts.removeAll(name);
    parts.removeDuplicates();
    return parts.join(comma);
}

} // namespace

QList<PlaceSearch::Found> PlaceSearch::readPhoton(const QByteArray& json)
{
    QList<Found> result;
    const QJsonArray features = QJsonDocument::fromJson(json)[QLatin1String("features")].toArray();
    for (const QJsonValue& feature : features) {
        const QJsonObject p = feature[QLatin1String("properties")].toObject();
        const auto text = [&p](const char* key) { return p.value(QLatin1String(key)).toString(); };
        const QString key = text("osm_key");
        if (key != QLatin1String("place") && key != QLatin1String("boundary"))
            continue;
        const QJsonArray position =
            feature[QLatin1String("geometry")][QLatin1String("coordinates")].toArray();
        Found found;
        found.osmId = text("osm_type") + QString::number(p.value(QLatin1String("osm_id")).toInteger());
        found.area.name = text("name");
        found.area.center = {position.at(1).toDouble(200.0), position.at(0).toDouble(200.0), 0.0};
        if (found.area.name.isEmpty() || !found.area.center.isValid())
            continue;
        found.area.names.insert(QStringLiteral("en"), found.area.name);
        found.area.region = joined({text("city"), text("state"), text("country")}, found.area.name);
        const QJsonArray extent = p.value(QLatin1String("extent")).toArray(); // west, north, east, south
        const GeoPoint& c = found.area.center;
        found.area.bounds = {c.longitudeDeg, c.latitudeDeg, c.longitudeDeg, c.latitudeDeg};
        if (extent.size() == 4)
            found.area.bounds = {extent[0].toDouble(), extent[3].toDouble(), extent[2].toDouble(),
                                 extent[1].toDouble()};
        // A town and its municipality are one place for us.
        const bool known = std::any_of(result.cbegin(), result.cend(), [&found, &extent](const Found& other) {
            const GeoBounds& a = other.area.bounds;
            const GeoBounds& b = found.area.bounds;
            const bool sameExtent = !extent.isEmpty() && a.west == b.west && a.south == b.south &&
                                    a.east == b.east && a.north == b.north;
            return (sameExtent || other.area.name == found.area.name) &&
                   std::abs(other.area.center.latitudeDeg - found.area.center.latitudeDeg) < SamePlaceDeg &&
                   std::abs(other.area.center.longitudeDeg - found.area.center.longitudeDeg) < SamePlaceDeg;
        });
        if (!known)
            result.append(found);
    }
    return result;
}

void PlaceSearch::addNames(QList<Found>& found, const QByteArray& json, const QString& language)
{
    for (const QJsonValue& place : QJsonDocument::fromJson(json).array()) {
        const QString id = place[QLatin1String("osm_type")].toString().left(1).toUpper() +
                           QString::number(place[QLatin1String("osm_id")].toInteger());
        const auto it =
            std::find_if(found.begin(), found.end(), [&id](const Found& f) { return f.osmId == id; });
        if (it == found.end())
            continue;
        MapArea& area = it->area;
        const QJsonObject names = place[QLatin1String("namedetails")].toObject();
        for (const char* code : {"en", "hy", "fa"}) {
            const QString name = names.value(QStringLiteral("name:") + QLatin1String(code)).toString();
            if (!name.isEmpty())
                area.names.insert(QLatin1String(code), name);
        }
        area.name = area.names.value(language, area.name);
        const QJsonObject address = place[QLatin1String("address")].toObject();
        QStringList parts;
        for (const char* key : {"city", "province", "state", "country"})
            parts.append(address.value(QLatin1String(key)).toString());
        if (const QString region =
                joined(parts, area.name,
                       language == QLatin1String("fa") ? QStringLiteral("، ") : QStringLiteral(", "));
            !region.isEmpty())
            area.region = region;
    }
}

QList<MapArea> findPlaces(Http& http, const QString& text, const QString& language, int most)
{
    QUrl search(QStringLiteral("https://photon.komoot.io/api/"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("q"), QString::fromLatin1(QUrl::toPercentEncoding(text)));
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("15"));
    query.addQueryItem(QStringLiteral("lang"), QStringLiteral("en"));
    for (const char* layer : {"city", "district", "locality", "county", "state"})
        query.addQueryItem(QStringLiteral("layer"), QLatin1String(layer));
    search.setQuery(query);
    QList<PlaceSearch::Found> found = PlaceSearch::readPhoton(http.get(search)).mid(0, most);
    if (found.isEmpty())
        return {};

    QStringList ids;
    for (const PlaceSearch::Found& place : std::as_const(found))
        ids.append(place.osmId);
    QUrl lookup(QStringLiteral("https://nominatim.openstreetmap.org/lookup"));
    lookup.setQuery(
        QStringLiteral("format=jsonv2&namedetails=1&addressdetails=1&accept-language=%1&osm_ids=%2")
            .arg(language + QStringLiteral(",en"), ids.join(QLatin1Char(','))));
    try {
        PlaceSearch::addNames(found, http.get(lookup), language);
    } catch (const MapError&) { // the English names will do
    }
    QList<MapArea> areas;
    for (const PlaceSearch::Found& place : std::as_const(found))
        areas.append(place.area);
    return areas;
}

} // namespace TerraGlide
