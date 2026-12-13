# SPDX-License-Identifier: GPL-3.0-or-later
# Locates the official OpenFX SDK (https://github.com/AcademySoftwareFoundation/openfx),
# downloading it if necessary. Works from a git clone AND from a plain ZIP download
# (no git needed). The folder layout is discovered, not assumed, so SDK reorganisations
# between releases do not break the build.
#
# Output variables:  OFX_FOUND  OFX_SDK_ROOT  OFX_INCLUDE_DIRS  OFX_SUPPORT_SOURCES
#
# Search order: PGF_OFX_ROOT -> third_party/openfx -> <build>/openfx-sdk -> download.

set(PGF_OFX_ROOT "" CACHE PATH "Use this OpenFX SDK folder (skips search and download)")
set(PGF_OFX_URL "https://github.com/AcademySoftwareFoundation/openfx/archive/refs/heads/main.zip"
    CACHE STRING "OpenFX SDK archive to download (use a release/commit .zip for reproducible builds)")
set(PGF_OFX_SHA256 "" CACHE STRING "Optional SHA256 of the SDK archive (pins the download)")
option(PGF_OFX_AUTO_FETCH "Download the OpenFX SDK automatically when it is not found" ON)

# Pick the shortest path from a list (avoids matching copies inside Examples/ etc.).
function(_pgf_shortest out)
    set(best "")
    set(best_len 999999)
    foreach(p IN LISTS ARGN)
        string(LENGTH "${p}" l)
        if(l LESS best_len)
            set(best "${p}")
            set(best_len ${l})
        endif()
    endforeach()
    set(${out} "${best}" PARENT_SCOPE)
endfunction()

# Scan <root>; on success sets OFX_* variables in the caller's scope.
function(_pgf_scan root)
    if(NOT IS_DIRECTORY "${root}")
        return()
    endif()
    file(GLOB_RECURSE _core    "${root}/ofxCore.h")
    file(GLOB_RECURSE _sup_h   "${root}/ofxsImageEffect.h")
    file(GLOB_RECURSE _proc_h  "${root}/ofxsProcessing.H")
    file(GLOB_RECURSE _sup_cpp "${root}/ofxsImageEffect.cpp")
    if(NOT _core OR NOT _sup_h OR NOT _proc_h OR NOT _sup_cpp)
        message(STATUS "OpenFX scan of '${root}': incomplete "
                       "(ofxCore.h=${_core} ofxsImageEffect.h=${_sup_h} ofxsProcessing.H=${_proc_h} ofxsImageEffect.cpp=${_sup_cpp})")
        return()
    endif()
    _pgf_shortest(_core_f ${_core})
    _pgf_shortest(_sup_h_f ${_sup_h})
    _pgf_shortest(_proc_h_f ${_proc_h})
    _pgf_shortest(_sup_cpp_f ${_sup_cpp})
    get_filename_component(_inc_core "${_core_f}" DIRECTORY)
    get_filename_component(_inc_sup  "${_sup_h_f}" DIRECTORY)
    get_filename_component(_inc_proc "${_proc_h_f}" DIRECTORY)
    get_filename_component(_lib_dir  "${_sup_cpp_f}" DIRECTORY)
    file(GLOB _srcs "${_lib_dir}/*.cpp")
    # Optional OpenGL text-rendering helpers are not needed and pull in GL headers.
    list(FILTER _srcs EXCLUDE REGEX "ofxsOGL")
    set(OFX_FOUND TRUE PARENT_SCOPE)
    set(OFX_SDK_ROOT "${root}" PARENT_SCOPE)
    set(OFX_INCLUDE_DIRS "${_inc_core};${_inc_sup};${_inc_proc}" PARENT_SCOPE)
    set(OFX_SUPPORT_SOURCES "${_srcs}" PARENT_SCOPE)
endfunction()

set(OFX_FOUND FALSE)

if(PGF_OFX_ROOT)
    _pgf_scan("${PGF_OFX_ROOT}")
    if(NOT OFX_FOUND)
        message(FATAL_ERROR "PGF_OFX_ROOT='${PGF_OFX_ROOT}' does not contain a usable OpenFX SDK "
                            "(need ofxCore.h, ofxsImageEffect.h, ofxsProcessing.H, ofxsImageEffect.cpp).")
    endif()
endif()
foreach(_cand IN ITEMS "${CMAKE_SOURCE_DIR}/third_party/openfx" "${CMAKE_BINARY_DIR}/openfx-sdk")
    if(NOT OFX_FOUND)
        _pgf_scan("${_cand}")
    endif()
endforeach()

if(NOT OFX_FOUND AND PGF_OFX_AUTO_FETCH)
    set(_zip "${CMAKE_BINARY_DIR}/openfx-sdk.zip")
    set(_dest "${CMAKE_BINARY_DIR}/openfx-sdk")
    message(STATUS "Downloading OpenFX SDK: ${PGF_OFX_URL}")
    if(PGF_OFX_SHA256)
        file(DOWNLOAD "${PGF_OFX_URL}" "${_zip}" EXPECTED_HASH SHA256=${PGF_OFX_SHA256}
             STATUS _dl_status TLS_VERIFY ON)
    else()
        file(DOWNLOAD "${PGF_OFX_URL}" "${_zip}" STATUS _dl_status TLS_VERIFY ON)
    endif()
    list(GET _dl_status 0 _dl_code)
    list(GET _dl_status 1 _dl_msg)
    if(NOT _dl_code EQUAL 0)
        message(WARNING "OpenFX SDK download failed: ${_dl_msg}")
    else()
        file(SHA256 "${_zip}" _zip_sha)
        message(STATUS "OpenFX SDK archive SHA256: ${_zip_sha}")
        file(REMOVE_RECURSE "${_dest}")
        file(ARCHIVE_EXTRACT INPUT "${_zip}" DESTINATION "${_dest}")
        _pgf_scan("${_dest}")
        file(WRITE "${CMAKE_BINARY_DIR}/openfx-sdk-info.txt"
             "url=${PGF_OFX_URL}\nsha256=${_zip_sha}\nroot=${OFX_SDK_ROOT}\n")
    endif()
endif()

if(OFX_FOUND)
    list(LENGTH OFX_SUPPORT_SOURCES _n)
    message(STATUS "OpenFX SDK root:    ${OFX_SDK_ROOT}")
    message(STATUS "OpenFX include dirs: ${OFX_INCLUDE_DIRS}")
    message(STATUS "OpenFX Support sources: ${_n} files")
endif()
