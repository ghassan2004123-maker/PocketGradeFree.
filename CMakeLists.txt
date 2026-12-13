# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(PocketGradeFree VERSION 0.1.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static MSVC runtime: no Visual C++ Redistributable needed on the user's PC.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(PGF_BUILD_TESTS  "Build unit tests" ON)
option(PGF_BUILD_PLUGIN "Build the OpenFX plugin (downloads the SDK if needed)" ${WIN32})
option(PGF_REQUIRE_OFX  "Fail configuration if the plugin cannot be built" OFF)

find_package(Threads REQUIRED)

# ---- engine (no OFX dependency; unit-testable anywhere) ----
add_library(pgf_engine STATIC
    src/core/ColorSpaces.cpp
    src/core/Pipeline.cpp
    src/engine/CpuBackend.cpp)
target_include_directories(pgf_engine PUBLIC src)
if(MSVC)
    target_compile_options(pgf_engine PRIVATE /W4 /utf-8)
else()
    target_compile_options(pgf_engine PRIVATE -Wall -Wextra)
endif()

if(PGF_BUILD_TESTS)
    enable_testing()
    add_executable(pgf_tests tests/test_core.cpp)
    target_link_libraries(pgf_tests PRIVATE pgf_engine Threads::Threads)
    if(MSVC)
        target_compile_options(pgf_tests PRIVATE /W4 /utf-8)
    endif()
    add_test(NAME core COMMAND pgf_tests)
endif()

# ---- OpenFX plugin ----
if(PGF_BUILD_PLUGIN)
    include(cmake/OpenFXSdk.cmake)
    if(OFX_FOUND)
        add_library(PocketGradeFree MODULE src/ofx/PocketGradePlugin.cpp ${OFX_SUPPORT_SOURCES})
        target_include_directories(PocketGradeFree PRIVATE ${OFX_INCLUDE_DIRS})
        target_link_libraries(PocketGradeFree PRIVATE pgf_engine)
        target_compile_definitions(PocketGradeFree PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS
            # Older OpenFX Support code may use std::auto_ptr etc., removed from C++17 by default in MSVC.
            _HAS_AUTO_PTR_ETC=1 _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS)
        set_target_properties(PocketGradeFree PROPERTIES
            PREFIX "" SUFFIX ".ofx"
            LIBRARY_OUTPUT_DIRECTORY
                "${CMAKE_BINARY_DIR}/bundle/$<CONFIG>/PocketGradeFree.ofx.bundle/Contents/Win64")
        if(MSVC)
            target_compile_options(PocketGradeFree PRIVATE /utf-8)
            # Belt and braces: guarantee the two mandatory OFX entry points are exported
            # (link fails loudly if the symbols do not exist).
            target_link_options(PocketGradeFree PRIVATE /EXPORT:OfxGetNumberOfPlugins /EXPORT:OfxGetPlugin)
        endif()
        install(TARGETS PocketGradeFree LIBRARY DESTINATION PocketGradeFree.ofx.bundle/Contents/Win64)
    else()
        set(_msg "OpenFX SDK not found and could not be downloaded.\n"
                 "  Manual fix: download ${PGF_OFX_URL}\n"
                 "  unzip it to third_party/openfx (or pass -DPGF_OFX_ROOT=<folder>) and re-run.")
        if(PGF_REQUIRE_OFX)
            message(FATAL_ERROR ${_msg})
        else()
            message(WARNING ${_msg})
        endif()
    endif()
endif()
