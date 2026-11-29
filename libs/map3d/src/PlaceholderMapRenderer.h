// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/map3d/IMapRenderer.h"

#include <QLabel>

namespace TerraGlide {

/// Stand-in 3D view until the osgEarth renderer exists: shows which data it would render.
class PlaceholderMapRenderer final : public QLabel, public IMapRenderer
{
    Q_OBJECT

public:
    explicit PlaceholderMapRenderer(QWidget* parent = nullptr);

    [[nodiscard]] QWidget* widget() override { return this; }
    [[nodiscard]] QString backendName() const override { return QStringLiteral("placeholder"); }

    void loadCatalog(const DataCatalog& catalog) override;
    void setState(const SimulationState& state) override;

protected:
    void changeEvent(QEvent* event) override;

private:
    void refresh();

    QString m_catalogName;
    int m_layerCount = 0;
    int m_missingCount = 0;
    SimulationState m_state;
};

} // namespace TerraGlide
