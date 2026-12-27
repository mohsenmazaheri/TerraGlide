# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# New maps from the internet: finds a place, asks for the sizes, downloads and installs. The only part of the
# program that uses the network, and only when the user asks for a map.
tg_add_library(maps
    SOURCES
        src/AiHelper.cpp
        src/AiHelper.h
        src/BuildingMerge.cpp
        src/BuildingMerge.h
        src/Http.cpp
        src/Http.h
        src/MapArea.cpp
        src/MapBuilder.cpp
        src/MapPlan.cpp
        src/MapService.cpp
        src/MapSources.h
        src/MapStore.cpp
        src/MbtilesWriter.cpp
        src/MbtilesWriter.h
        src/PlaceSearch.cpp
        src/PlaceSearch.h
        src/Pmtiles.cpp
        src/Pmtiles.h
        src/Scenes.cpp
        src/Scenes.h
        include/terraglide/maps/MapArea.h
        include/terraglide/maps/MapBuilder.h
        include/terraglide/maps/MapPlan.h
        include/terraglide/maps/MapService.h
        include/terraglide/maps/MapStore.h
    DEPENDS
        TerraGlide::geocore
        TerraGlide::data
        TerraGlide::tiles
        Qt6::Core
        Qt6::Gui)
target_link_libraries(tg_maps PRIVATE Qt6::Network Qt6::Sql ZLIB::ZLIB)
# For the tests: the readers of the answers and files.
target_include_directories(tg_maps INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>)
if(TG_HAVE_OSGEARTH)
    target_link_libraries(tg_maps PRIVATE GDAL::GDAL)
    target_compile_definitions(tg_maps PRIVATE TG_HAVE_GDAL=1)
endif()
