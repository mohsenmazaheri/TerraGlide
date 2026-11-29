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
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Wcast-align -Wunused
            -Woverloaded-virtual -Wnull-dereference -Wdouble-promotion -Wformat=2)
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
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endfunction()
