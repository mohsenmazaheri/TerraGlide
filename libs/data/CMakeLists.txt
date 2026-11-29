# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# Offline data catalog: which files hold elevation, imagery, 3D features and the 2D basemap.
tg_add_library(data
    SOURCES
        src/DataCatalog.cpp
        include/terraglide/data/DataCatalog.h
    DEPENDS
        TerraGlide::geocore
        Qt6::Core)
