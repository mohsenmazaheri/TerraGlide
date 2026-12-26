# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#
# cmake -DOUT=<folder> -DENV=<conda environment> -P CollectLicenses.cmake
# Copies the license texts of all conda packages that have a DLL in OUT to OUT/licenses/<package>/ and writes
# OUT/licenses/PACKAGES.txt with their versions, licenses and sources.
cmake_minimum_required(VERSION 3.25)
file(GLOB_RECURSE dlls "${OUT}/*.dll")
set(shipped "")
foreach(dll IN LISTS dlls)
    get_filename_component(name "${dll}" NAME)
    list(APPEND shipped "${name}")
endforeach()
list(REMOVE_ITEM shipped spatialite.dll) # our own, see packaging/spatialite.cpp

set(known osgEarth.dll osgdb_earth.dll osgdb_osgearth_engine_rex.dll osgdb_osgearth_vdatum_egm2008.dll
    osgdb_osgearth_vdatum_egm96.dll osgdb_stbdxt.dll) # built from source, not a conda package
set(list "Libraries in this folder, from conda-forge (https://conda-forge.org), unmodified.\n\n")
file(GLOB records "${ENV}/conda-meta/*.json")
foreach(record IN LISTS records)
    file(READ "${record}" json)
    string(REGEX MATCHALL "[^\"/\\\\]+\\.dll\"" names "${json}")
    list(TRANSFORM names REPLACE "\"$" "")
    set(ours FALSE)
    foreach(name IN LISTS names)
        if(name IN_LIST shipped)
            list(APPEND known "${name}")
            set(ours TRUE)
        endif()
    endforeach()
    if(NOT ours)
        continue()
    endif()
    string(JSON package GET "${json}" name)
    string(JSON version GET "${json}" version)
    string(JSON license GET "${json}" license)
    string(JSON url GET "${json}" url)
    string(JSON folder GET "${json}" extracted_package_dir)
    file(TO_CMAKE_PATH "${folder}" folder)
    string(APPEND list "${package} ${version}: ${license}\n    ${url}\n")
    if(package STREQUAL "libfreetype6") # its text is in the package "freetype"
        file(GLOB folder "${folder}/../freetype-${version}-*")
        list(FILTER folder EXCLUDE REGEX "\\.(conda|bz2)$")
    endif()
    file(GLOB texts "${folder}/info/licenses/*")
    if(texts)
        file(COPY ${texts} DESTINATION "${OUT}/licenses/${package}")
    elseif(NOT license STREQUAL "blessing") # SQLite is in the public domain
        message(FATAL_ERROR "no license text for ${package}")
    endif()
endforeach()
list(REMOVE_ITEM shipped ${known})
if(shipped)
    message(FATAL_ERROR "no package known for: ${shipped}")
endif()
file(WRITE "${OUT}/licenses/PACKAGES.txt" "${list}")
