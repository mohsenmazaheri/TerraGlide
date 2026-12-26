# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary

# Compiler warnings for TerraGlide's own targets (never applied to third-party code).
function(tg_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
        if(TG_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        # Not -Wnull-dereference: optimised GCC builds report it inside Qt's own headers.
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Wcast-align -Wunused
            -Woverloaded-virtual -Wdouble-promotion -Wformat=2)
        if(TG_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

# tg_add_library(<name> [STATIC|INTERFACE] SOURCES ... DEPENDS ...)
# Creates TerraGlide::<name> (target tg_<name>) with public headers in include/terraglide/<name>/.
function(tg_add_library name)
    cmake_parse_arguments(ARG "INTERFACE" "" "SOURCES;DEPENDS" ${ARGN})
    set(target tg_${name})
    if(ARG_INTERFACE)
        add_library(${target} INTERFACE)
        target_include_directories(${target} INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
        target_link_libraries(${target} INTERFACE ${ARG_DEPENDS})
    else()
        add_library(${target} STATIC ${ARG_SOURCES})
        target_include_directories(${target} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
        target_link_libraries(${target} PUBLIC ${ARG_DEPENDS})
        tg_set_warnings(${target})
    endif()
    add_library(TerraGlide::${name} ALIAS ${target})
endfunction()

# tg_add_test(<name> SOURCES ... DEPENDS ...) — a Qt Test executable registered with CTest.
# Runs with the offscreen platform and Qt's bin directory on PATH (Windows DLLs).
function(tg_add_test name)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDS" ${ARGN})
    add_executable(${name} ${ARG_SOURCES})
    target_link_libraries(${name} PRIVATE Qt6::Test ${ARG_DEPENDS})
    tg_set_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    # QT_FORCE_STDERR_LOGGING: fatal Qt errors go to the test log instead of a Windows message box.
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_FORCE_STDERR_LOGGING=1;${TG_RUNTIME_ENV}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endfunction()

# tg_write_qt_conf() — on Windows, a qt.conf next to the built executables pointing at the Qt install, so
# programs started from the build tree find Qt's plugins (conda's Qt only finds them through a qt.conf in
# the executable's own folder; the official Qt kits work without it, and it does no harm there).
function(tg_write_qt_conf)
    if(NOT WIN32 OR NOT QT6_INSTALL_PREFIX OR NOT EXISTS "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}")
        return()
    endif()
    set(dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
    if(NOT dir)
        set(dir "${CMAKE_BINARY_DIR}")
    endif()
    file(WRITE "${dir}/qt.conf"
        "[Paths]\nPrefix = ${QT6_INSTALL_PREFIX}\nPlugins = ${QT6_INSTALL_PLUGINS}\n"
        "Translations = ${QT6_INSTALL_TRANSLATIONS}\n")
endfunction()

# tg_runtime_environment(<out-var>) — GDAL_DATA and PROJ_DATA ("NAME=value" entries) found under
# CMAKE_PREFIX_PATH, for running tests and the demo from the build tree.
function(tg_runtime_environment out)
    set(result "")
    foreach(prefix IN LISTS CMAKE_PREFIX_PATH)
        if(NOT prefix)
            continue()
        endif()
        if(EXISTS "${prefix}/share/proj/proj.db" AND NOT result MATCHES "PROJ_DATA=")
            list(APPEND result "PROJ_DATA=${prefix}/share/proj")
        endif()
        if(EXISTS "${prefix}/share/gdal" AND NOT result MATCHES "GDAL_DATA=")
            list(APPEND result "GDAL_DATA=${prefix}/share/gdal")
        endif()
    endforeach()
    set(${out} "${result}" PARENT_SCOPE)
endfunction()
