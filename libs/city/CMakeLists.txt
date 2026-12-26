# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# The city on the ground: buildings, trees and streets from the vector tiles, and the painted ground. No 3D
# engine here, so all of it is tested without a graphics card.
tg_add_library(city
    SOURCES
        src/City.cpp
        src/CityTile.cpp
        src/GroundPainter.cpp
        src/Triangulation.cpp
        include/terraglide/city/City.h
        include/terraglide/city/CityTile.h
        include/terraglide/city/GroundPainter.h
    DEPENDS
        TerraGlide::data
        TerraGlide::tiles
        Qt6::Gui)
