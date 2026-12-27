// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/maps/MapPlan.h"
#include "terraglide/maps/MapStore.h"

#include <atomic>
#include <functional>

namespace TerraGlide {

enum class BuildStep
{
    Basemap,
    Elevation,
    Imagery,
    Buildings,
};

/// Called often with the step and the share of the whole work that is done, 0 to 1.
using BuildProgress = std::function<void(BuildStep step, double done)>;

/// Downloads the files of a plan and installs them as a new map; returns its id. Blocks for minutes: call it
/// from a worker thread. Throws MapError or MapCancelled (see Http.h) and leaves nothing behind then.
QString buildMap(const MapPlan& plan, MapStore& store, const BuildProgress& progress,
                 const std::atomic_bool& cancelled);

} // namespace TerraGlide
