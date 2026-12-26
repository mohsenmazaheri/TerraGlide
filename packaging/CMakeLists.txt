# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary

# Only tools/package.sh builds this.
add_library(tg_no_spatialite SHARED EXCLUDE_FROM_ALL spatialite.cpp)
set_target_properties(tg_no_spatialite PROPERTIES OUTPUT_NAME spatialite AUTOMOC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}") # not beside the programs, they would load it
tg_set_warnings(tg_no_spatialite)
