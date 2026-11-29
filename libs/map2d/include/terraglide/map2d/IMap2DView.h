// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"
#include "terraglide/sim/SimulationState.h"

#include <QString>

class QWidget;

namespace TerraGlide {

/// The 2D city map beside the 3D view. Implementations: placeholder (phase 1), MapLibre Native Qt
/// (phase 5). Clicks on the map become commands to the simulator (phase 5), never direct camera moves.
class IMap2DView
{
public:
    virtual ~IMap2DView() = default;

    [[nodiscard]] virtual QWidget* widget() = 0;
    [[nodiscard]] virtual QString backendName() const = 0;

    virtual void loadCatalog(const DataCatalog& catalog) = 0;
    virtual void setState(const SimulationState& state) = 0;
    /// Label language for place and road names: "fa" or "en" (falls back to the local name).
    virtual void setLabelLanguage(const QString& code) = 0;
    [[nodiscard]] virtual QString labelLanguage() const = 0;
};

/// Creates the best available 2D view as a child of `parent` (which owns it).
[[nodiscard]] IMap2DView* createMap2DView(QWidget* parent);

} // namespace TerraGlide
