# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# 3D map view. Phase 1: interface + placeholder; phase 3 adds the osgEarth renderer.
tg_add_library(map3d
    SOURCES
        src/MapRendererFactory.cpp
        src/PlaceholderMapRenderer.cpp
        src/PlaceholderMapRenderer.h
        include/terraglide/map3d/IMapRenderer.h
    DEPENDS
        TerraGlide::sim
        TerraGlide::data
        Qt6::Widgets)
target_include_directories(tg_map3d PRIVATE src)
