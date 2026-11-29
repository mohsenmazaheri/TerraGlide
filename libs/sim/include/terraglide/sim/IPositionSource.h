// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/sim/SimulationState.h"

#include <QObject>

namespace TerraGlide {

/// Where the "GPS position" comes from. No hardware: typed in the GUI, set through the API, or
/// (later) replayed from a recorded track.
class IPositionSource : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    ~IPositionSource() override = default;

    [[nodiscard]] virtual GeoPoint lastPosition() const = 0;
    [[nodiscard]] virtual bool hasPosition() const = 0;

signals:
    void positionChanged(const TerraGlide::GeoPoint& position);
};

} // namespace TerraGlide
