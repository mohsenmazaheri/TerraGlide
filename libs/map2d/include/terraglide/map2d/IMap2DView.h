// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"
#include "terraglide/sim/SimulationState.h"

#include <QString>

#include <functional>

class QWidget;

namespace TerraGlide {

/// The 2D city map beside the 3D view. It follows the glider; a double-click asks the simulator to go
/// somewhere else, the view itself never moves the glider.
class IMap2DView
{
public:
    virtual ~IMap2DView() = default;

    [[nodiscard]] virtual QWidget* widget() = 0;
    [[nodiscard]] virtual QString backendName() const = 0;

    virtual void loadCatalog(const DataCatalog& catalog) = 0;
    virtual void setState(const SimulationState& state) = 0;
    /// Label language for place and road names: "en", "hy" or "fa".
    virtual void setLabelLanguage(const QString& code) = 0;
    [[nodiscard]] virtual QString labelLanguage() const = 0;
    /// Called with the place (altitude 0) the user double-clicked.
    virtual void setGoToHandler(std::function<void(const GeoPoint&)> handler) = 0;
};

/// Creates the 2D view as a child of `parent` (which owns it).
[[nodiscard]] IMap2DView* createMap2DView(QWidget* parent);

} // namespace TerraGlide
