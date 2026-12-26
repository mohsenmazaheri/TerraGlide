# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#
# cmake -DOUT=<folder> -DSEARCH=<dir;dir> -P CopyRuntimeDependencies.cmake
# Copies every DLL that the programs and plugins in OUT need next to them, except the ones of Windows itself
# and spatialite.dll, which tools/package.sh replaces.
cmake_minimum_required(VERSION 3.25)
file(GLOB programs "${OUT}/*.exe")
file(GLOB_RECURSE plugins "${OUT}/*/*.dll")
file(GET_RUNTIME_DEPENDENCIES
    EXECUTABLES ${programs}
    MODULES ${plugins}
    DIRECTORIES ${SEARCH}
    RESOLVED_DEPENDENCIES_VAR found
    UNRESOLVED_DEPENDENCIES_VAR missing
    PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-" "^spatialite\\.dll$"
    POST_EXCLUDE_REGEXES "[/\\\\][Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\]")
if(missing)
    message(FATAL_ERROR "libraries not found: ${missing}")
endif()
file(COPY ${found} DESTINATION "${OUT}")
list(LENGTH found count)
message(STATUS "${count} libraries")
