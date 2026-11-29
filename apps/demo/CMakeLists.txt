# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary

# The demo shell (window, options) is a library so the tests can use it.
add_library(tg_demo_shell STATIC
    MainWindow.cpp
    MainWindow.h
    DemoOptions.cpp
    DemoOptions.h)
target_include_directories(tg_demo_shell PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tg_demo_shell PUBLIC TerraGlide::ui TerraGlide::i18n Qt6::Widgets)
target_compile_definitions(tg_demo_shell PUBLIC TG_VERSION="${PROJECT_VERSION}")
tg_set_warnings(tg_demo_shell)

qt_add_executable(terraglide_demo main.cpp)
set_target_properties(terraglide_demo PROPERTIES
    OUTPUT_NAME TerraGlideDemo
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON)
target_link_libraries(terraglide_demo PRIVATE tg_demo_shell)
tg_set_warnings(terraglide_demo)

qt_add_resources(terraglide_demo demo_catalogs
    PREFIX /
    BASE ${PROJECT_SOURCE_DIR}/resources
    FILES ${PROJECT_SOURCE_DIR}/resources/catalogs/demo-tehran.json)
