# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
cmake_minimum_required(VERSION 3.25)

project(TerraGlide
    VERSION 0.2.0
    DESCRIPTION "Paraglider Simulator: fly over offline 3D maps of Yerevan and Tehran"
    LANGUAGES CXX)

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
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Sql LinguistTools)
find_package(ZLIB REQUIRED) # vector tiles are gzip-compressed
qt_standard_project_setup(I18N_SOURCE_LANGUAGE en I18N_TRANSLATED_LANGUAGES hy fa)

if(TG_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
endif()

# 3D renderer: osgEarth when available (AUTO), required (ON) or never (OFF, placeholder only).
set(TG_WITH_OSGEARTH AUTO CACHE STRING "Build the osgEarth 3D renderer: AUTO, ON or OFF")
set_property(CACHE TG_WITH_OSGEARTH PROPERTY STRINGS AUTO ON OFF)
set(TG_HAVE_OSGEARTH OFF)
if(NOT TG_WITH_OSGEARTH STREQUAL "OFF")
    if(TG_WITH_OSGEARTH STREQUAL "ON")
        find_package(osgEarth CONFIG REQUIRED)
    else()
        find_package(osgEarth CONFIG QUIET)
    endif()
    if(osgEarth_FOUND)
        find_package(Qt6 6.8 REQUIRED COMPONENTS OpenGL OpenGLWidgets)
        find_package(GDAL REQUIRED)
        set(TG_HAVE_OSGEARTH ON)
    endif()
endif()
message(STATUS "TerraGlide: osgEarth 3D renderer ${TG_HAVE_OSGEARTH} (osgEarth ${osgEarth_VERSION})")

tg_runtime_environment(TG_RUNTIME_ENV)
tg_write_qt_conf()

# Dependency direction: ui -> map3d, map2d, i18n -> sim, data, tiles -> geocore
add_subdirectory(libs/geocore)
add_subdirectory(libs/sim)
add_subdirectory(libs/data)
add_subdirectory(libs/tiles)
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

if(TG_BUILD_TESTS)
    add_subdirectory(tests)
endif()
