// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoPoint.h"

#include <QDir>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace TerraGlide {

struct GeoBounds
{
    double west = 0.0;
    double south = 0.0;
    double east = 0.0;
    double north = 0.0;

    [[nodiscard]] bool isValid() const;
    [[nodiscard]] bool contains(const GeoPoint& point) const;
    [[nodiscard]] GeoPoint center() const;
};

enum class LayerKind
{
    Elevation,   ///< DEM (GeoTIFF/COG)
    Imagery,     ///< satellite or aerial imagery (COG, GeoPackage, MBTiles)
    Features,    ///< vector features for the 3D view (GeoPackage: places, roads)
    VectorTiles, ///< 2D basemap (MBTiles with MVT)
};

struct DataLayer
{
    QString id;
    LayerKind kind = LayerKind::Imagery;
    QString relativePath;  ///< as written in the catalog
    QString absolutePath;  ///< resolved against the data root
    QString verticalDatum; ///< elevation only, e.g. "EGM2008"
    QString attribution;
    bool exists = false;   ///< whether the file was there when the catalog was loaded
};

/// A JSON description of one offline data set (see resources/catalogs/*.json). Paths are relative to
/// a data root so the same catalog works on every machine and operating system.
class DataCatalog
{
public:
    /// Parses a catalog; returns nullopt and sets *error for malformed JSON or invalid content.
    /// Missing data files are not an error: see missingFiles().
    static std::optional<DataCatalog> fromJson(const QByteArray& json, const QDir& dataRoot,
                                               QString* error = nullptr);
    static std::optional<DataCatalog> load(const QString& catalogFile, const QDir& dataRoot,
                                           QString* error = nullptr);

    [[nodiscard]] const QString& name() const { return m_name; }
    [[nodiscard]] const GeoBounds& bounds() const { return m_bounds; }
    [[nodiscard]] const GeoPoint& home() const { return m_home; }
    [[nodiscard]] const QList<DataLayer>& layers() const { return m_layers; }

    [[nodiscard]] const DataLayer* layer(const QString& id) const;
    [[nodiscard]] QList<DataLayer> layersOf(LayerKind kind) const;
    [[nodiscard]] QStringList missingFiles() const;
    [[nodiscard]] QStringList attributions() const; ///< unique, in catalog order

private:
    QString m_name;
    GeoBounds m_bounds;
    GeoPoint m_home;
    QList<DataLayer> m_layers;
};

[[nodiscard]] QString layerKindToString(LayerKind kind);
[[nodiscard]] std::optional<LayerKind> layerKindFromString(const QString& text);

} // namespace TerraGlide
