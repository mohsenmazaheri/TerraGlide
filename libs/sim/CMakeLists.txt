# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# Simulation: shared state, fixed-step clock, position sources (flight model follows in phase 4).
tg_add_library(sim
    SOURCES
        src/SimulationClock.cpp
        src/ManualPositionSource.cpp
        include/terraglide/sim/SimulationState.h
        include/terraglide/sim/SimulationClock.h
        include/terraglide/sim/IPositionSource.h
        include/terraglide/sim/ManualPositionSource.h
    DEPENDS
        TerraGlide::geocore
        Qt6::Core)
