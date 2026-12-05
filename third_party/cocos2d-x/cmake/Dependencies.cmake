# Pinned package versions and source provenance are maintained in the adjacent
# dependencies.lock.cmake and documented in DEPENDENCIES.md.
include("${CMAKE_CURRENT_LIST_DIR}/../dependencies.lock.cmake")

if(NOT GD101_WIN64_DEPS_ROOT)
    message(FATAL_ERROR
        "Set GD101_WIN64_DEPS_ROOT to the audited static x64 package prefix. "
        "See third_party/cocos2d-x/DEPENDENCIES.md.")
endif()
list(PREPEND CMAKE_PREFIX_PATH "${GD101_WIN64_DEPS_ROOT}")

# GLEW's upstream CMake config has no package-version file. Select its static
# imported target and verify the actual installed header's semantic version.
set(GLEW_USE_STATIC_LIBS ON)
find_package(GLEW CONFIG REQUIRED
    PATHS "${GD101_WIN64_DEPS_ROOT}"
    NO_DEFAULT_PATH
)
if(NOT TARGET GLEW::GLEW)
    message(FATAL_ERROR "GLEW config did not export GLEW::GLEW.")
endif()
get_target_property(_gd101_glew_type GLEW::GLEW TYPE)
if(NOT _gd101_glew_type STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "GLEW::GLEW must be the static library built from the pinned source.")
endif()
find_path(_gd101_glew_include_root GL/glew.h
    PATHS "${GD101_WIN64_DEPS_ROOT}/include"
    NO_DEFAULT_PATH
)
if(NOT _gd101_glew_include_root)
    message(FATAL_ERROR "Pinned GLEW headers were not found under GD101_WIN64_DEPS_ROOT/include.")
endif()
file(STRINGS "${_gd101_glew_include_root}/GL/glew.h" _gd101_glew_version_lines
    REGEX "^#define GLEW_VERSION_(MAJOR|MINOR|MICRO)[ \t]+[0-9]+")
set(_gd101_glew_major "")
set(_gd101_glew_minor "")
set(_gd101_glew_micro "")
foreach(_line IN LISTS _gd101_glew_version_lines)
    if(_line MATCHES "GLEW_VERSION_MAJOR[ \t]+([0-9]+)")
        set(_gd101_glew_major "${CMAKE_MATCH_1}")
    elseif(_line MATCHES "GLEW_VERSION_MINOR[ \t]+([0-9]+)")
        set(_gd101_glew_minor "${CMAKE_MATCH_1}")
    elseif(_line MATCHES "GLEW_VERSION_MICRO[ \t]+([0-9]+)")
        set(_gd101_glew_micro "${CMAKE_MATCH_1}")
    endif()
endforeach()
set(_gd101_found_glew_version
    "${_gd101_glew_major}.${_gd101_glew_minor}.${_gd101_glew_micro}")
if(NOT _gd101_found_glew_version STREQUAL GD101_GLEW_VERSION)
    message(FATAL_ERROR
        "Expected GLEW ${GD101_GLEW_VERSION}, found '${_gd101_found_glew_version}' "
        "in ${_gd101_glew_include_root}/GL/glew.h.")
endif()

find_package(ZLIB ${GD101_ZLIB_VERSION} EXACT CONFIG REQUIRED COMPONENTS static
    PATHS "${GD101_WIN64_DEPS_ROOT}"
    NO_DEFAULT_PATH
)
if(NOT TARGET ZLIB::ZLIBSTATIC)
    message(FATAL_ERROR "The pinned zlib package must export its static component.")
endif()
if(NOT TARGET ZLIB::ZLIB)
    add_library(ZLIB::ZLIB ALIAS ZLIB::ZLIBSTATIC)
endif()
find_package(PNG ${GD101_PNG_VERSION} EXACT CONFIG REQUIRED
    PATHS "${GD101_WIN64_DEPS_ROOT}"
    NO_DEFAULT_PATH
)
get_target_property(_gd101_png_links PNG::PNG INTERFACE_LINK_LIBRARIES)
if(NOT "${_gd101_png_links}" MATCHES "png_static" OR NOT TARGET PNG::png_static)
    message(FATAL_ERROR "PNG::PNG must resolve to the static libpng target built from the pinned source.")
endif()
get_target_property(_gd101_png_type PNG::png_static TYPE)
if(NOT _gd101_png_type STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "PNG::png_static must be a static library.")
endif()
find_package(libjpeg-turbo ${GD101_JPEG_VERSION} EXACT CONFIG REQUIRED
    PATHS "${GD101_WIN64_DEPS_ROOT}"
    NO_DEFAULT_PATH
)

if(NOT TARGET libjpeg-turbo::jpeg-static)
    message(FATAL_ERROR
        "libjpeg-turbo ${GD101_JPEG_VERSION} did not export its static CMake target. "
        "Rebuild the pinned static package; see third_party/cocos2d-x/DEPENDENCIES.md.")
endif()
set(_gd101_jpeg_target libjpeg-turbo::jpeg-static)
get_target_property(_gd101_jpeg_type ${_gd101_jpeg_target} TYPE)
if(NOT _gd101_jpeg_type STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "The pinned libjpeg-turbo target must be static.")
endif()
if(NOT TARGET JPEG::JPEG)
    add_library(JPEG::JPEG ALIAS ${_gd101_jpeg_target})
endif()

# libtiff exports TIFF::tiff from its config package; normalize the target name
# used by the Cocos target while retaining that pinned static package.
find_package(TIFF ${GD101_TIFF_VERSION} EXACT CONFIG REQUIRED
    PATHS "${GD101_WIN64_DEPS_ROOT}"
    NO_DEFAULT_PATH
)
if(NOT TARGET TIFF::TIFF AND TARGET TIFF::tiff)
    add_library(TIFF::TIFF ALIAS TIFF::tiff)
endif()
get_target_property(_gd101_tiff_type TIFF::TIFF TYPE)
if(NOT _gd101_tiff_type STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "TIFF::TIFF must be the static libtiff target built from the pinned source.")
endif()
foreach(_required_target IN ITEMS
        GLEW::GLEW ZLIB::ZLIB ZLIB::ZLIBSTATIC PNG::PNG JPEG::JPEG TIFF::TIFF)
    if(NOT TARGET "${_required_target}")
        message(FATAL_ERROR
            "The pinned Win64 dependency package did not define ${_required_target}. "
            "See third_party/cocos2d-x/DEPENDENCIES.md for the required static package build.")
    endif()
endforeach()

set(GD101_COCOS_EXTERNAL_TARGETS
    GLEW::GLEW
    PNG::PNG
    "${_gd101_jpeg_target}"
    TIFF::TIFF
    ZLIB::ZLIBSTATIC
)
set(GD101_COCOS_WIN32_SYSTEM_LIBRARIES
    opengl32
    user32
    gdi32
    shell32
    winmm
)

# Legacy project dependencies intentionally not selected by this source list.
set(GD101_COCOS_EXCLUDED_DEPENDENCIES
    libwebp       # decoder omitted; GD101_ENABLE_WEBP is fail-closed
    libiconv      # no calls in the selected source manifest
    pthreadVCE2   # replaced by CCTextureCacheThreading.h
)
