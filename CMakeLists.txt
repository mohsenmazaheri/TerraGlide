# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
cmake_minimum_required(VERSION 3.25)

project(TerraGlide
    VERSION 0.1.0
    DESCRIPTION "Offline 3D + 2D map module with a flight-navigation simulator"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TG_BUILD_DEMO "Build the demo application" ON)
option(TG_BUILD_TESTS "Build the unit tests" ON)
option(TG_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(TerraGlideHelpers)

# Qt 6.8 LTS is the minimum; newer Qt 6 releases work too.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets LinguistTools)
qt_standard_project_setup(I18N_SOURCE_LANGUAGE en I18N_TRANSLATED_LANGUAGES fa)

if(TG_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
endif()

# Dependency direction: ui -> map3d, map2d, i18n -> sim, data -> geocore
add_subdirectory(libs/geocore)
add_subdirectory(libs/sim)
add_subdirectory(libs/data)
add_subdirectory(libs/i18n)
add_subdirectory(libs/map3d)
add_subdirectory(libs/map2d)
add_subdirectory(libs/ui)

set(tg_translated_targets tg_i18n tg_map3d tg_map2d tg_ui)
if(TG_BUILD_DEMO)
    add_subdirectory(apps/demo)
    list(APPEND tg_translated_targets tg_demo_shell)
endif()

# One Persian translation file for all libraries and the demo, compiled into :/i18n/terraglide_fa.qm
# inside tg_i18n. `cmake --build <dir> --target update_translations` refreshes it from the sources.
qt_add_translations(tg_i18n
    TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/translations/terraglide_fa.ts
    SOURCE_TARGETS ${tg_translated_targets}
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -no-obsolete -locations none)

if(TG_BUILD_TESTS)
    add_subdirectory(tests)
endif()
