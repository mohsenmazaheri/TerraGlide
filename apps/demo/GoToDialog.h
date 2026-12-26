// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoBounds.h"

#include <QDialog>

class QDoubleSpinBox;

namespace TerraGlide::Demo {

/// Asks for a GPS position (latitude, longitude, altitude) inside the current map.
class GoToDialog : public QDialog
{
    Q_OBJECT

public:
    GoToDialog(const GeoBounds& bounds, const GeoPoint& current, QWidget* parent = nullptr);

    [[nodiscard]] GeoPoint position() const;

private:
    QDoubleSpinBox* m_latitude = nullptr;
    QDoubleSpinBox* m_longitude = nullptr;
    QDoubleSpinBox* m_altitude = nullptr;
};

} // namespace TerraGlide::Demo
