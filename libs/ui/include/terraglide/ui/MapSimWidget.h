// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"
#include "terraglide/sim/FlightController.h"
#include "terraglide/sim/SimulationState.h"
#include "terraglide/tiles/PlaceIndex.h"

#include <QWidget>

#include <optional>

class QSplitter;

namespace TerraGlide {

class FlightHud;
class IMap2DView;
class IMapRenderer;

/// The simulator as one widget: 3D view with instruments, 2D map beside it and room for a control panel
/// below the map. Host applications create it, give it a data catalog and read stateChanged().
class MapSimWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MapSimWidget(QWidget* parent = nullptr);
    ~MapSimWidget() override;

    /// Shows another map and puts the glider at its start point.
    void setCatalog(const DataCatalog& catalog);
    [[nodiscard]] const std::optional<DataCatalog>& catalog() const { return m_catalog; }

    /// Moves the glider to a "GPS" position. False for invalid coordinates or a place outside the map.
    bool setPosition(const GeoPoint& position);
    /// Flies to a place of the map: arrives a little before it, looking at it, and marks it in the 3D view.
    void visit(const Place& place);
    /// Puts the cursor into the place search on the 2D map.
    void startSearch();
    /// Back to the start point of the map.
    void restart();

    [[nodiscard]] FlightController& controller() { return m_controller; }
    [[nodiscard]] const SimulationState& state() const { return m_controller.state(); }

    /// Puts a widget (usually FlightControlPanel) below the 2D map; it becomes a child of this one.
    void setSidePanel(QWidget* panel);

    [[nodiscard]] IMapRenderer* mapRenderer() const { return m_map3d; }
    [[nodiscard]] IMap2DView* map2DView() const { return m_map2d; }
    [[nodiscard]] FlightHud* hud() const { return m_hud; }

    [[nodiscard]] static QString cameraModeName(CameraMode mode);

signals:
    void stateChanged(const TerraGlide::SimulationState& state);

protected:
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void applyState(const SimulationState& state);
    void applyLanguage();
    void placeHud();

    FlightController m_controller;
    std::optional<DataCatalog> m_catalog;
    QSplitter* m_columns = nullptr;
    QSplitter* m_side = nullptr;
    IMapRenderer* m_map3d = nullptr;
    IMap2DView* m_map2d = nullptr;
    FlightHud* m_hud = nullptr;
};

} // namespace TerraGlide
