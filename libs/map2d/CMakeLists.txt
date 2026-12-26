# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# 2D map view: draws OpenStreetMap vector tiles with QPainter, so Persian and Armenian labels are shaped
# by Qt itself and no extra map engine is needed.
tg_add_library(map2d
    SOURCES
        src/Map2DViewFactory.cpp
        src/MapViewport.cpp
        src/PlaceSearch.cpp
        src/TilePainter.cpp
        src/VectorMapView.cpp
        src/MapViewport.h
        src/PlaceSearch.h
        src/TilePainter.h
        src/VectorMapView.h
        include/terraglide/map2d/IMap2DView.h
    DEPENDS
        TerraGlide::sim
        TerraGlide::data
        TerraGlide::tiles
        Qt6::Widgets)
target_link_libraries(tg_map2d PRIVATE TerraGlide::i18n)
target_include_directories(tg_map2d PRIVATE src INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>)
