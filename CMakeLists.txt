# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
cmake_minimum_required(VERSION 3.25)

project(TerraGlide
    VERSION 0.3.0
    DESCRIPTION "Paraglider Simulator: fly over offline 3D maps of Yerevan and any city you add"
    LANGUAGES CXX)
if(WIN32)
    enable_language(RC) # the program icon
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TG_BUILD_DEMO "Build the demo application" ON)
option(TG_BUILD_TESTS "Build the unit tests" ON)
option(TG_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# Incremental linking has produced programs that crash before main(); a full link takes only a second.
if(MSVC)
    string(REPLACE "/INCREMENTAL" "/INCREMENTAL:NO" CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO
        "${CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO}")
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(TerraGlideHelpers)

# Qt 6.8 LTS is the minimum; newer Qt 6 releases work too.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Sql Network LinguistTools)
find_package(ZLIB REQUIRED) # vector tiles are gzip-compressed
qt_standard_project_setup(I18N_SOURCE_LANGUAGE en I18N_TRANSLATED_LANGUAGES hy fa)

if(TG_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
endif()

# The 3D view needs osgEarth. OFF builds everything else and shows a notice instead of the 3D view.
option(TG_WITH_OSGEARTH "Build the osgEarth 3D view" ON)
set(TG_HAVE_OSGEARTH OFF)
if(TG_WITH_OSGEARTH)
    find_package(osgEarth CONFIG QUIET)
    if(NOT osgEarth_FOUND)
        message(FATAL_ERROR
            "osgEarth was not found, so the 3D view cannot be built.\n"
            "Use the conda environment: see \"Build and run\" in README.md. In Qt Creator or Visual Studio choose "
            "the preset \"Paraglider Simulator\" (tools/ide-setup.sh writes it), not a plain Qt kit.\n"
            "To build without the 3D view on purpose: -DTG_WITH_OSGEARTH=OFF")
    endif()
    find_package(Qt6 6.8 REQUIRED COMPONENTS OpenGL OpenGLWidgets)
    find_package(GDAL REQUIRED)
    set(TG_HAVE_OSGEARTH ON)
endif()
message(STATUS "TerraGlide: osgEarth 3D renderer ${TG_HAVE_OSGEARTH} (osgEarth ${osgEarth_VERSION})")

tg_runtime_environment(TG_RUNTIME_ENV)
tg_write_qt_conf()

# Dependency direction: ui -> map3d, map2d, i18n -> sim, data, tiles -> geocore; maps -> data, tiles
add_subdirectory(libs/geocore)
add_subdirectory(libs/sim)
add_subdirectory(libs/data)
add_subdirectory(libs/tiles)
add_subdirectory(libs/city)
add_subdirectory(libs/maps)
add_subdirectory(libs/i18n)
add_subdirectory(libs/map3d)
add_subdirectory(libs/map2d)
add_subdirectory(libs/ui)

set(tg_translated_targets tg_i18n tg_map3d tg_map2d tg_ui)
if(TG_BUILD_DEMO)
    add_subdirectory(apps/demo)
    list(APPEND tg_translated_targets tg_demo_shell)
endif()

# One translation file per language for all libraries and the demo, compiled into :/i18n/terraglide_<code>.qm
# inside tg_i18n. `cmake --build <dir> --target update_translations` refreshes it from the sources.
qt_add_translations(tg_i18n
    TS_FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/translations/terraglide_hy.ts
        ${CMAKE_CURRENT_SOURCE_DIR}/translations/terraglide_fa.ts
    SOURCE_TARGETS ${tg_translated_targets}
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -no-obsolete -locations none)

if(WIN32)
    add_subdirectory(packaging)
endif()

if(TG_BUILD_TESTS)
    add_subdirectory(tests)
endif()
