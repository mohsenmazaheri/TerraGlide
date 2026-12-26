// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QPolygonF>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <optional>

namespace TerraGlide {

enum class GeometryType
{
    Unknown,
    Point,
    Line,
    Polygon,
};

struct TileFeature
{
    GeometryType type = GeometryType::Unknown;
    QList<QPolygonF> parts; ///< points, lines or rings; coordinates in [0, 1] across the tile
    QHash<QString, QVariant> tags;

    [[nodiscard]] QString tag(const char* name) const { return tags.value(QLatin1String(name)).toString(); }
};

struct TileLayer
{
    QString name;
    QList<TileFeature> features;
};

/// A decoded Mapbox Vector Tile (version 2). Coordinates are normalised, so callers never see the
/// layer extents.
class VectorTile
{
public:
    /// Decodes an uncompressed tile; nullopt when the data is damaged. With `onlyLayers`, all other
    /// layers are skipped without being decoded.
    static std::optional<VectorTile> decode(const QByteArray& data, const QStringList& onlyLayers = {});

    [[nodiscard]] const QList<TileLayer>& layers() const { return m_layers; }
    [[nodiscard]] const TileLayer* layer(const QString& name) const;

private:
    QList<TileLayer> m_layers;
};

} // namespace TerraGlide
