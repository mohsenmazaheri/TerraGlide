# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# The public widget host applications embed: 3D view + 2D view + HUD.
tg_add_library(ui
    SOURCES
        src/MapSimWidget.cpp
        include/terraglide/ui/MapSimWidget.h
    DEPENDS
        TerraGlide::map3d
        TerraGlide::map2d
        TerraGlide::i18n
        TerraGlide::sim
        TerraGlide::data
        Qt6::Widgets)
