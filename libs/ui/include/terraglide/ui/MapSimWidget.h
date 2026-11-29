// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"
#include "terraglide/sim/ManualPositionSource.h"
#include "terraglide/sim/SimulationState.h"

#include <QWidget>

#include <optional>

class QLabel;
class QSplitter;

namespace TerraGlide {

class IMap2DView;
class IMapRenderer;

/// The TerraGlide module as one widget: 3D view and 2D map side by side, with a HUD below.
/// Host applications create it, give it a data catalog and a position, and read stateChanged().
class MapSimWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MapSimWidget(QWidget* parent = nullptr);
    ~MapSimWidget() override;

    void setCatalog(const DataCatalog& catalog);
    [[nodiscard]] const std::optional<DataCatalog>& catalog() const { return m_catalog; }

    /// Moves the camera to a "GPS" position. Returns false for an invalid latitude/longitude.
    bool setPosition(const GeoPoint& position);
    void setCameraMode(CameraMode mode);
    void setState(const SimulationState& state);
    [[nodiscard]] const SimulationState& state() const { return m_state; }

    [[nodiscard]] IMapRenderer* mapRenderer() const { return m_map3d; }
    [[nodiscard]] IMap2DView* map2DView() const { return m_map2d; }
    [[nodiscard]] QString hudText() const;

    [[nodiscard]] static QString cameraModeName(CameraMode mode);

signals:
    void stateChanged(const TerraGlide::SimulationState& state);

protected:
    void changeEvent(QEvent* event) override;

private:
    void publishState();
    void updateHud();
    void applyLanguage();

    ManualPositionSource m_positionSource;
    SimulationState m_state;
    std::optional<DataCatalog> m_catalog;
    QSplitter* m_splitter = nullptr;
    IMapRenderer* m_map3d = nullptr;
    IMap2DView* m_map2d = nullptr;
    QLabel* m_hud = nullptr;
};

} // namespace TerraGlide
