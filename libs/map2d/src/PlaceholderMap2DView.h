// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/map2d/IMap2DView.h"

#include <QLabel>

namespace TerraGlide {

/// Stand-in 2D view until the MapLibre view exists.
class PlaceholderMap2DView final : public QLabel, public IMap2DView
{
    Q_OBJECT

public:
    explicit PlaceholderMap2DView(QWidget* parent = nullptr);

    [[nodiscard]] QWidget* widget() override { return this; }
    [[nodiscard]] QString backendName() const override { return QStringLiteral("placeholder"); }

    void loadCatalog(const DataCatalog& catalog) override;
    void setState(const SimulationState& state) override;
    void setLabelLanguage(const QString& code) override;

    [[nodiscard]] QString labelLanguage() const override { return m_labelLanguage; }

protected:
    void changeEvent(QEvent* event) override;

private:
    void refresh();

    bool m_hasBasemap = false;
    QString m_labelLanguage = QStringLiteral("en");
    SimulationState m_state;
};

} // namespace TerraGlide
