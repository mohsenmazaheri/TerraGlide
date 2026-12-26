# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
# Offline OpenStreetMap vector tiles: MBTiles files, Mapbox Vector Tile decoding, place names.
tg_add_library(tiles
    SOURCES
        src/HaloText.cpp
        src/LabelPlacer.cpp
        src/LabelText.cpp
        src/MbtilesReader.cpp
        src/PlaceFinder.cpp
        src/PlaceIndex.cpp
        src/SearchText.cpp
        src/VectorTile.cpp
        src/WebMercator.cpp
        include/terraglide/tiles/HaloText.h
        include/terraglide/tiles/LabelPlacer.h
        include/terraglide/tiles/LabelText.h
        include/terraglide/tiles/MbtilesReader.h
        include/terraglide/tiles/PlaceFinder.h
        include/terraglide/tiles/PlaceIndex.h
        include/terraglide/tiles/SearchText.h
        include/terraglide/tiles/TileId.h
        include/terraglide/tiles/VectorTile.h
        include/terraglide/tiles/WebMercator.h
    DEPENDS
        TerraGlide::geocore
        Qt6::Core
        Qt6::Gui)
target_link_libraries(tg_tiles PRIVATE Qt6::Sql ZLIB::ZLIB)
