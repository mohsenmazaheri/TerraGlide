// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QColor>

class QApplication;

namespace TerraGlide::Theme {

inline constexpr QColor Panel{0x17, 0x21, 0x2F};
inline constexpr QColor Raised{0x22, 0x30, 0x43};
inline constexpr QColor Line{0x36, 0x47, 0x5F};
inline constexpr QColor Text{0xEE, 0xF2, 0xF7};
inline constexpr QColor Muted{0xA5, 0xB4, 0xC7};
inline constexpr QColor Accent{0xFF, 0x6B, 0x35}; ///< the orange of the canopy

/// Loads the bundled fonts (Vazirmatn for Latin and Persian, Noto Sans Armenian) and gives the
/// application its dark instrument-panel look. Optional for host applications with their own style.
void apply(QApplication& application);

} // namespace TerraGlide::Theme
