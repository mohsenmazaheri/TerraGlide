// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <numbers>

namespace TerraGlide {

constexpr double degreesToRadians(double degrees) { return degrees * std::numbers::pi / 180.0; }
constexpr double radiansToDegrees(double radians) { return radians * 180.0 / std::numbers::pi; }

/// Wraps an angle to [0, 360) — headings.
double normalizeDegrees360(double degrees);

/// Wraps an angle to [-180, 180) — longitudes and signed angle differences.
double normalizeDegrees180(double degrees);

/// Shortest signed turn from `from` to `to`, in [-180, 180).
double angleDifferenceDegrees(double from, double to);

} // namespace TerraGlide
