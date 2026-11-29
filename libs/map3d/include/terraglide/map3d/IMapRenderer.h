// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"
#include "terraglide/sim/SimulationState.h"

#include <QString>

class QWidget;

namespace TerraGlide {

/// The 3D view. Implementations: placeholder (phase 1), osgEarth (phase 3), Rocky (later, optional).
/// The view only reads SimulationState; it never moves the camera on its own.
class IMapRenderer
{
public:
    virtual ~IMapRenderer() = default;

    [[nodiscard]] virtual QWidget* widget() = 0;
    [[nodiscard]] virtual QString backendName() const = 0;

    virtual void loadCatalog(const DataCatalog& catalog) = 0;
    virtual void setState(const SimulationState& state) = 0;
};

/// Creates the best available 3D renderer as a child of `parent` (which owns it).
[[nodiscard]] IMapRenderer* createMapRenderer(QWidget* parent);

} // namespace TerraGlide
