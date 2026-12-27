// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/data/DataCatalog.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace TerraGlide {

namespace {

constexpr int SupportedVersion = 1;
constexpr double DefaultHomeAltitudeM = 1500.0;

std::optional<DataCatalog> fail(QString* error, const QString& message)
{
    if (error)
        *error = message;
    return std::nullopt;
}

/// "city": {"lowFloors": [1, 2], "highFloors": [4, 9], "pitchedRoofs": 0.5, "walls": ["#d8cdbb", ...],
/// "inventHouses": true}, all optional.
bool readCityStyle(const QJsonObject& object, CityStyle& style)
{
    const auto range = [&object](const char* key, int& low, int& high) {
        const QJsonValue value = object.value(QLatin1String(key));
        if (value.isUndefined())
            return true;
        low = value.toArray().at(0).toInt();
        high = value.toArray().at(1).toInt();
        return low >= 1 && low <= high && high <= 100;
    };
    if (!range("lowFloors", style.lowFloorsMin, style.lowFloorsMax) ||
        !range("highFloors", style.highFloorsMin, style.highFloorsMax))
        return false;
    style.pitchedRoofs = object.value(QLatin1String("pitchedRoofs")).toDouble(style.pitchedRoofs);
    if (!(style.pitchedRoofs >= 0.0 && style.pitchedRoofs <= 1.0))
        return false;
    style.inventHouses = object.value(QLatin1String("inventHouses")).toBool();
    if (object.contains(QLatin1String("walls"))) {
        style.walls.clear();
        for (const QJsonValue& value : object.value(QLatin1String("walls")).toArray()) {
            bool ok = false;
            const QString text = value.toString();
            const uint rgb = text.mid(1).toUInt(&ok, 16);
            if (!ok || text.size() != 7 || text.front() != QLatin1Char('#'))
                return false;
            style.walls.append(0xFF000000U | rgb);
        }
    }
    return !style.walls.isEmpty();
}

} // namespace

QString layerKindToString(LayerKind kind)
{
    switch (kind) {
    case LayerKind::Elevation:
        return QStringLiteral("elevation");
    case LayerKind::Imagery:
        return QStringLiteral("imagery");
    case LayerKind::Features:
        return QStringLiteral("features");
    case LayerKind::VectorTiles:
        return QStringLiteral("vectorTiles");
    case LayerKind::Buildings:
        return QStringLiteral("buildings");
    }
    return {};
}

std::optional<LayerKind> layerKindFromString(const QString& text)
{
    for (LayerKind kind : {LayerKind::Elevation, LayerKind::Imagery, LayerKind::Features,
                           LayerKind::VectorTiles, LayerKind::Buildings}) {
        if (layerKindToString(kind) == text)
            return kind;
    }
    return std::nullopt;
}

std::optional<DataCatalog> DataCatalog::fromJson(const QByteArray& json, const QDir& dataRoot, QString* error)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return fail(error, QStringLiteral("invalid JSON: %1").arg(parseError.errorString()));
    if (!doc.isObject())
        return fail(error, QStringLiteral("the catalog must be a JSON object"));
    const QJsonObject root = doc.object();

    if (root.value(QLatin1String("version")).toInt() != SupportedVersion)
        return fail(error, QStringLiteral("unsupported catalog version (expected %1)").arg(SupportedVersion));

    DataCatalog catalog;
    catalog.m_name = root.value(QLatin1String("name")).toString();
    if (catalog.m_name.isEmpty())
        return fail(error, QStringLiteral("\"name\" is required"));
    const QJsonObject names = root.value(QLatin1String("names")).toObject();
    for (auto it = names.begin(); it != names.end(); ++it)
        catalog.m_localNames.insert(it.key(), it.value().toString());

    const QJsonArray bounds = root.value(QLatin1String("bounds")).toArray();
    if (bounds.size() != 4)
        return fail(error, QStringLiteral("\"bounds\" must be [west, south, east, north]"));
    for (const QJsonValue& value : bounds) {
        if (!value.isDouble())
            return fail(error, QStringLiteral("\"bounds\" must contain numbers"));
    }
    catalog.m_bounds = {bounds[0].toDouble(), bounds[1].toDouble(), bounds[2].toDouble(),
                        bounds[3].toDouble()};
    if (!catalog.m_bounds.isValid())
        return fail(error, QStringLiteral("\"bounds\" is not a valid area"));

    catalog.m_home = catalog.m_bounds.center();
    catalog.m_home.altitudeM = DefaultHomeAltitudeM;
    if (root.contains(QLatin1String("home"))) {
        const QJsonObject home = root.value(QLatin1String("home")).toObject();
        const GeoPoint point{home.value(QLatin1String("lat")).toDouble(qQNaN()),
                             home.value(QLatin1String("lon")).toDouble(qQNaN()),
                             home.value(QLatin1String("alt")).toDouble(DefaultHomeAltitudeM)};
        if (!point.isValid())
            return fail(error, QStringLiteral("\"home\" needs a valid lat and lon"));
        catalog.m_home = point;
        catalog.m_homeHeadingDeg = home.value(QLatin1String("heading")).toDouble(0.0);
    }

    if (root.contains(QLatin1String("city")) &&
        !readCityStyle(root.value(QLatin1String("city")).toObject(), catalog.m_cityStyle))
        return fail(error,
                    QStringLiteral("\"city\" has a wrong number of floors, roof share or wall colour"));

    const QJsonArray layers = root.value(QLatin1String("layers")).toArray();
    if (layers.isEmpty())
        return fail(error, QStringLiteral("\"layers\" must list at least one layer"));

    QSet<QString> ids;
    for (const QJsonValue& value : layers) {
        const QJsonObject object = value.toObject();
        DataLayer layer;
        layer.id = object.value(QLatin1String("id")).toString();
        if (layer.id.isEmpty())
            return fail(error, QStringLiteral("every layer needs an \"id\""));
        if (ids.contains(layer.id))
            return fail(error, QStringLiteral("duplicate layer id \"%1\"").arg(layer.id));
        ids.insert(layer.id);

        const auto kind = layerKindFromString(object.value(QLatin1String("kind")).toString());
        if (!kind)
            return fail(error, QStringLiteral("layer \"%1\": unknown \"kind\"").arg(layer.id));
        layer.kind = *kind;

        layer.relativePath = object.value(QLatin1String("path")).toString();
        if (layer.relativePath.isEmpty())
            return fail(error, QStringLiteral("layer \"%1\": \"path\" is required").arg(layer.id));
        layer.absolutePath = QDir::cleanPath(dataRoot.absoluteFilePath(layer.relativePath));
        layer.exists = QFileInfo(layer.absolutePath).isFile();
        layer.verticalDatum = object.value(QLatin1String("verticalDatum")).toString();
        layer.attribution = object.value(QLatin1String("attribution")).toString();
        catalog.m_layers.append(layer);
    }
    return catalog;
}

std::optional<DataCatalog> DataCatalog::load(const QString& catalogFile, const QDir& dataRoot, QString* error)
{
    QFile file(catalogFile);
    if (!file.open(QIODevice::ReadOnly))
        return fail(error, QStringLiteral("cannot open %1: %2").arg(catalogFile, file.errorString()));
    return fromJson(file.readAll(), dataRoot, error);
}

QString DataCatalog::name(const QString& languageCode) const
{
    return m_localNames.value(languageCode, m_name);
}

const DataLayer* DataCatalog::layer(const QString& id) const
{
    for (const DataLayer& candidate : m_layers) {
        if (candidate.id == id)
            return &candidate;
    }
    return nullptr;
}

QList<DataLayer> DataCatalog::layersOf(LayerKind kind) const
{
    QList<DataLayer> result;
    for (const DataLayer& candidate : m_layers) {
        if (candidate.kind == kind)
            result.append(candidate);
    }
    return result;
}

QStringList DataCatalog::missingFiles() const
{
    QStringList result;
    for (const DataLayer& candidate : m_layers) {
        if (!candidate.exists)
            result.append(candidate.absolutePath);
    }
    return result;
}

QStringList DataCatalog::attributions() const
{
    QStringList result;
    for (const DataLayer& candidate : m_layers) {
        if (!candidate.attribution.isEmpty() && !result.contains(candidate.attribution))
            result.append(candidate.attribution);
    }
    return result;
}

} // namespace TerraGlide
