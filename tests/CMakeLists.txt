# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
tg_add_test(tst_geocore SOURCES tst_geocore.cpp DEPENDS TerraGlide::geocore Qt6::Core)
tg_add_test(tst_sim SOURCES tst_sim.cpp DEPENDS TerraGlide::sim)
tg_add_test(tst_data SOURCES tst_data.cpp DEPENDS TerraGlide::data)
tg_add_test(tst_i18n SOURCES tst_i18n.cpp DEPENDS TerraGlide::i18n Qt6::Gui)
tg_add_test(tst_ui SOURCES tst_ui.cpp DEPENDS TerraGlide::ui TerraGlide::i18n)
target_compile_definitions(tst_data PRIVATE TG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

if(TG_BUILD_DEMO)
    tg_add_test(tst_demo SOURCES tst_demo.cpp DEPENDS tg_demo_shell)
    target_compile_definitions(tst_demo PRIVATE TG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
endif()
