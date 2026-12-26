# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# Simulation: shared state, fixed-step clock, paraglider model and the controller that runs it.
tg_add_library(sim
    SOURCES
        src/FlightController.cpp
        src/ParagliderModel.cpp
        src/SimulationClock.cpp
        include/terraglide/sim/FlightController.h
        include/terraglide/sim/ParagliderModel.h
        include/terraglide/sim/SimulationClock.h
        include/terraglide/sim/SimulationState.h
    DEPENDS
        TerraGlide::geocore
        Qt6::Core)
