# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# Widgets: MapSimWidget (3D view + 2D map + instruments) and the controls to fly it.
tg_add_library(ui
    SOURCES
        src/FlightControlPanel.cpp
        src/FlightHud.cpp
        src/JoystickWidget.cpp
        src/KeyboardPilot.cpp
        src/MapSimWidget.cpp
        src/Theme.cpp
        include/terraglide/ui/FlightControlPanel.h
        include/terraglide/ui/FlightHud.h
        include/terraglide/ui/JoystickWidget.h
        include/terraglide/ui/KeyboardPilot.h
        include/terraglide/ui/MapSimWidget.h
        include/terraglide/ui/Theme.h
    DEPENDS
        TerraGlide::map3d
        TerraGlide::map2d
        TerraGlide::i18n
        TerraGlide::sim
        TerraGlide::data
        Qt6::Widgets)

file(GLOB tg_fonts CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/resources/fonts/*.ttf)
qt_add_resources(tg_ui tg_ui_fonts PREFIX / BASE ${PROJECT_SOURCE_DIR}/resources FILES ${tg_fonts} ${PROJECT_SOURCE_DIR}/resources/icons/tick.png)
