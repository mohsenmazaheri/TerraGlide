// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/sim/IPositionSource.h"

namespace TerraGlide {

/// A position entered by the user ("go to") or by the host application through the API.
class ManualPositionSource final : public IPositionSource
{
    Q_OBJECT

public:
    using IPositionSource::IPositionSource;

    /// Returns false (and keeps the old position) for an invalid latitude/longitude.
    bool setPosition(const GeoPoint& position);

    [[nodiscard]] GeoPoint lastPosition() const override { return m_position; }
    [[nodiscard]] bool hasPosition() const override { return m_hasPosition; }

private:
    GeoPoint m_position;
    bool m_hasPosition = false;
};

} // namespace TerraGlide
