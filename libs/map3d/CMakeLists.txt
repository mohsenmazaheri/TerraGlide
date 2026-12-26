# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# 3D map view: IMapRenderer, the placeholder, and the osgEarth renderer when osgEarth is available.
set(map3d_sources
    src/CameraRig.cpp
    src/MapRendererFactory.cpp
    src/PlaceholderMapRenderer.cpp
    src/PlaceholderMapRenderer.h
    include/terraglide/map3d/CameraRig.h
    include/terraglide/map3d/IMapRenderer.h)

if(TG_HAVE_OSGEARTH)
    list(APPEND map3d_sources
        src/osgearth/CityMesh.cpp
        src/osgearth/CityMesh.h
        src/osgearth/CityScene.cpp
        src/osgearth/CityScene.h
        src/osgearth/EarthMapBuilder.cpp
        src/osgearth/EarthMapBuilder.h
        src/osgearth/GliderModel.cpp
        src/osgearth/GliderModel.h
        src/osgearth/OsgEarthRenderer.cpp
        src/osgearth/OsgEarthRenderer.h
        src/osgearth/PlaceOverlay.cpp
        src/osgearth/PlaceOverlay.h
        src/osgearth/SkyAndHaze.cpp
        src/osgearth/SkyAndHaze.h
        src/osgearth/StreetImageLayer.cpp
        src/osgearth/StreetImageLayer.h
        src/osgearth/TerrainHeights.cpp
        src/osgearth/TerrainHeights.h)
endif()

tg_add_library(map3d
    SOURCES ${map3d_sources}
    DEPENDS
        TerraGlide::sim
        TerraGlide::data
        TerraGlide::tiles
        Qt6::Widgets)
target_include_directories(tg_map3d PRIVATE src)

if(TG_HAVE_OSGEARTH)
    target_link_libraries(tg_map3d PRIVATE TerraGlide::city osgEarth::osgEarth GDAL::GDAL Qt6::OpenGL Qt6::OpenGLWidgets)
    target_compile_definitions(tg_map3d PRIVATE TG_HAVE_OSGEARTH=1)
    # Lets tests reach the osgEarth internals (EarthMapBuilder) without making them public API.
    target_include_directories(tg_map3d INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>)
endif()
