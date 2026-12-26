// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/sim/SimulationState.h"

#include <QList>
#include <QString>
#include <QWidget>

namespace TerraGlide {

/// The instrument strip over the 3D view: speed, altitude, height above ground, climb and heading, and a
/// note when paused or held at the edge of the map.
class FlightHud : public QWidget
{
    Q_OBJECT

public:
    explicit FlightHud(QWidget* parent = nullptr);

    void setState(const SimulationState& state);
    /// Everything shown, as plain text ("Speed 40 km/h ...").
    [[nodiscard]] QString text() const;

    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    struct Cell
    {
        QString caption;
        QString value;
    };

    void refresh();

    SimulationState m_state;
    QList<Cell> m_cells;
    QString m_note;
};

} // namespace TerraGlide
