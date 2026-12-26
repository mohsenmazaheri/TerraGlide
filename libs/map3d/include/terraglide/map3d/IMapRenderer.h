// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"
#include "terraglide/sim/SimulationState.h"
#include "terraglide/tiles/PlaceIndex.h"

#include <QString>

#include <optional>

class QWidget;

namespace TerraGlide {

/// The 3D view. Implementations: osgEarth, and a placeholder for builds or machines without it.
/// The view only reads SimulationState; the mouse changes the camera, never the glider.
class IMapRenderer
{
public:
    virtual ~IMapRenderer() = default;

    [[nodiscard]] virtual QWidget* widget() = 0;
    [[nodiscard]] virtual QString backendName() const = 0;

    virtual void loadCatalog(const DataCatalog& catalog) = 0;
    virtual void setState(const SimulationState& state) = 0;
    /// Label language for place names: "en", "hy" or "fa".
    virtual void setLabelLanguage(const QString& code) = 0;
    /// Points out one place, whatever hides it; nullopt = none. A new map has none.
    virtual void setMarkedPlace(const std::optional<Place>&) {}
    /// Terrain height above the WGS84 ellipsoid, or nullopt when unknown.
    [[nodiscard]] virtual std::optional<double> groundHeight(const GeoPoint& point) const = 0;
    /// Top of the building at a point above the ellipsoid, or nullopt where none is drawn.
    [[nodiscard]] virtual std::optional<double> roofHeight(const GeoPoint&) const { return std::nullopt; }
};

/// Creates the best available 3D renderer as a child of `parent` (which owns it).
[[nodiscard]] IMapRenderer* createMapRenderer(QWidget* parent);

} // namespace TerraGlide
