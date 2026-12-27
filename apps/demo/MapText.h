// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/maps/MapService.h"

#include <QString>

class QPushButton;

namespace TerraGlide::Demo {

/// "118 MB", "1.3 GB" in the language of the program.
[[nodiscard]] QString sizeText(quint64 bytes);
/// What went wrong and what to do about it.
[[nodiscard]] QString failureText(MapService::Failure failure);

/// Colours the button that goes on.
void makePrimary(QPushButton* button);

} // namespace TerraGlide::Demo
