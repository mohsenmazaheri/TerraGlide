# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# 2D map view. Phase 1: interface + placeholder; phase 5 adds the MapLibre Native Qt view.
tg_add_library(map2d
    SOURCES
        src/Map2DViewFactory.cpp
        src/PlaceholderMap2DView.cpp
        src/PlaceholderMap2DView.h
        include/terraglide/map2d/IMap2DView.h
    DEPENDS
        TerraGlide::sim
        TerraGlide::data
        Qt6::Widgets)
target_include_directories(tg_map2d PRIVATE src)
