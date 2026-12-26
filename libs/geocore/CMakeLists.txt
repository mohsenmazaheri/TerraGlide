# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# Geodesy and units: plain C++, no Qt.
tg_add_library(geocore
    SOURCES
        src/Angles.cpp
        src/Geodesy.cpp
        src/LocalFrame.cpp
        include/terraglide/geocore/Angles.h
        include/terraglide/geocore/GeoBounds.h
        include/terraglide/geocore/GeoPoint.h
        include/terraglide/geocore/Geodesy.h
        include/terraglide/geocore/LocalFrame.h)
