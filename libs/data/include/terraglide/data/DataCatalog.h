// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoBounds.h"
#include "terraglide/geocore/GeoPoint.h"

#include <optional>
#include <QDir>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace TerraGlide {

enum class LayerKind
{
    Elevation,   ///< DEM (GeoTIFF/COG)
    Imagery,     ///< satellite or aerial imagery (COG, GeoPackage, MBTiles)
    Features,    ///< vector features for the 3D view (GeoPackage: places, roads)
    VectorTiles, ///< 2D basemap (MBTiles with MVT)
    Buildings,   ///< more complete buildings for the 3D view (MBTiles with MVT)
};

struct DataLayer
{
    QString id;
    LayerKind kind = LayerKind::Imagery;
    QString relativePath;  ///< as written in the catalog
    QString absolutePath;  ///< resolved against the data root
    QString verticalDatum; ///< elevation only, e.g. "EGM2008"
    QString attribution;
    bool exists = false; ///< whether the file was there when the catalog was loaded
};

/// What the houses of a city look like where the map does not say it.
struct CityStyle
{
    int lowFloorsMin = 2; ///< houses with a small footprint
    int lowFloorsMax = 3;
    int highFloorsMin = 3; ///< blocks
    int highFloorsMax = 6;
    double pitchedRoofs = 0.3; ///< share of the small houses with a pitched roof, 0 to 1
    bool inventHouses = false; ///< fills streets without any mapped houses with made-up ones
    /// Colours of the walls, 0xAARRGGBB.
    QList<quint32> walls{0xFFD8CDBBU, 0xFFCFC4B4U, 0xFFE2DACBU, 0xFFBFB6AAU};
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
    /// The name in a UI language ("en", "hy", "fa"); falls back to name().
    [[nodiscard]] QString name(const QString& languageCode) const;
    [[nodiscard]] const GeoBounds& bounds() const { return m_bounds; }
    [[nodiscard]] const GeoPoint& home() const { return m_home; }
    [[nodiscard]] double homeHeadingDeg() const { return m_homeHeadingDeg; }
    [[nodiscard]] const CityStyle& cityStyle() const { return m_cityStyle; }
    [[nodiscard]] const QList<DataLayer>& layers() const { return m_layers; }

    [[nodiscard]] const DataLayer* layer(const QString& id) const;
    [[nodiscard]] QList<DataLayer> layersOf(LayerKind kind) const;
    [[nodiscard]] QStringList missingFiles() const;
    [[nodiscard]] QStringList attributions() const; ///< unique, in catalog order

private:
    QString m_name;
    QHash<QString, QString> m_localNames;
    GeoBounds m_bounds;
    GeoPoint m_home;
    double m_homeHeadingDeg = 0.0;
    CityStyle m_cityStyle;
    QList<DataLayer> m_layers;
};

[[nodiscard]] QString layerKindToString(LayerKind kind);
[[nodiscard]] std::optional<LayerKind> layerKindFromString(const QString& text);

} // namespace TerraGlide
