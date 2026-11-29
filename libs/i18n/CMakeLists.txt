# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# Runtime language switching (English / Persian) and locale-aware formatting.
tg_add_library(i18n
    SOURCES
        src/LanguageManager.cpp
        src/LocalFormat.cpp
        include/terraglide/i18n/LanguageManager.h
        include/terraglide/i18n/LocalFormat.h
    DEPENDS
        TerraGlide::geocore
        Qt6::Core
        Qt6::Gui)
# The translations are compiled into this library by qt_add_translations in the root CMakeLists.txt.
