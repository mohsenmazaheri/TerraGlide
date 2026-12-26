// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/map3d/IMapRenderer.h"

#include <QLabel>

namespace TerraGlide {

/// Stand-in 3D view for builds without osgEarth and for tests without OpenGL.
class PlaceholderMapRenderer final : public QLabel, public IMapRenderer
{
    Q_OBJECT

public:
    explicit PlaceholderMapRenderer(QWidget* parent = nullptr);

    [[nodiscard]] QWidget* widget() override { return this; }
    [[nodiscard]] QString backendName() const override { return QStringLiteral("placeholder"); }

    void loadCatalog(const DataCatalog& catalog) override;
    void setState(const SimulationState&) override {}
    void setLabelLanguage(const QString&) override {}
    [[nodiscard]] std::optional<double> groundHeight(const GeoPoint&) const override { return std::nullopt; }

protected:
    void changeEvent(QEvent* event) override;

private:
    void refresh();

    QString m_catalogName;
    int m_layerCount = 0;
    int m_missingCount = 0;
};

} // namespace TerraGlide
