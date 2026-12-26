# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
tg_add_test(tst_geocore SOURCES tst_geocore.cpp DEPENDS TerraGlide::geocore Qt6::Core)
tg_add_test(tst_sim SOURCES tst_sim.cpp DEPENDS TerraGlide::sim)
tg_add_test(tst_data SOURCES tst_data.cpp DEPENDS TerraGlide::data)
tg_add_test(tst_tiles SOURCES tst_tiles.cpp DEPENDS TerraGlide::tiles Qt6::Sql)
tg_add_test(tst_i18n SOURCES tst_i18n.cpp DEPENDS TerraGlide::i18n Qt6::Gui)
tg_add_test(tst_map2d SOURCES tst_map2d.cpp DEPENDS TerraGlide::map2d TerraGlide::tiles Qt6::Sql)
tg_add_test(tst_map3d SOURCES tst_map3d.cpp DEPENDS TerraGlide::map3d)
tg_add_test(tst_ui SOURCES tst_ui.cpp DEPENDS TerraGlide::ui TerraGlide::i18n)
target_compile_definitions(tst_data PRIVATE TG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
if(TG_HAVE_OSGEARTH)
    tg_add_test(tst_osgearth SOURCES tst_osgearth.cpp DEPENDS TerraGlide::map3d TerraGlide::tiles osgEarth::osgEarth
                Qt6::OpenGLWidgets)
    target_compile_definitions(tst_osgearth PRIVATE TG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
endif()
if(TG_BUILD_DEMO)
    tg_add_test(tst_demo SOURCES tst_demo.cpp DEPENDS tg_demo_shell)
    tg_add_test(tst_window SOURCES tst_window.cpp DEPENDS tg_demo_shell)
    target_compile_definitions(tst_window PRIVATE TG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
endif()

# The widget tests run without OpenGL (offscreen platform): they use the placeholder 3D view.
foreach(test tst_map3d tst_ui tst_demo)
    if(TARGET ${test})
        set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT "TG_RENDERER=placeholder")
    endif()
endforeach()
