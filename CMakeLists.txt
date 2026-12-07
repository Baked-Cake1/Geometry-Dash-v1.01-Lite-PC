cmake_minimum_required(VERSION 3.18)
project(GeometryDashLitePort LANGUAGES C CXX)

# The ARM APK library is analysis-only. Cocos2d-x is a curated source slice behind
# the optional Windows x64 target; the default host core and tests remain headless.
option(GD101_BUILD_SIMULATION "Build the headless level/parser simulation" ON)
option(GD101_BUILD_TESTS "Build and register host core tests" ON)
option(GD101_BUILD_WIN64_CLIENT "Build the optional Cocos2d-x Windows x64 client" OFF)
set(GD101_WIN64_CLIENT_EXTRA_SOURCES "" CACHE STRING "Optional additional Win64 client source files")
set(GD101_WIN64_DEPS_ROOT "" CACHE PATH "Install prefix containing audited static Win64 dependency packages")
set(GD101_WIN64_ASSET_DIR "" CACHE PATH "Optional extracted/bundled APK assets directory to copy beside the Win64 executable")
option(GD101_ENABLE_WEBP "Enable the unbundled WebP decoder (currently unsupported; requires a separately audited dependency)" OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(gd101_core STATIC
    src/core/animation_timeline.cpp
    src/core/checkpoint_routes.cpp
    src/core/level_catalog.cpp
    src/core/local_assets.cpp
    src/core/level_data.cpp
    src/core/player_physics.cpp
    src/core/standard_cube_physics.cpp
    src/core/standard_ship_physics.cpp
    src/core/run_progress.cpp
    src/core/section_scan.cpp
    src/platform/mobile_stubs.cpp
)
target_include_directories(gd101_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(gd101_core PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(gd101_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(gd101_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

if(WIN32)
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "Geometry Dash Lite desktop target is Windows x64; configure an x64 toolchain/generator.")
    endif()
    target_compile_definitions(gd101_core PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX GD101_PLATFORM_WINDOWS=1)
    message(STATUS "Windows 10 x64 target requested; toolchain: ${CMAKE_CXX_COMPILER_ID}")
else()
    target_compile_definitions(gd101_core PUBLIC GD101_PLATFORM_HOST=1)
endif()

if(GD101_BUILD_SIMULATION)
    add_executable(gd101_sim src/sim/main.cpp)
    target_link_libraries(gd101_sim PRIVATE gd101_core)
endif()

if(GD101_BUILD_TESTS)
    enable_testing()
    add_executable(gd101_core_tests tests/test_core.cpp)
    target_link_libraries(gd101_core_tests PRIVATE gd101_core)
    add_test(NAME gd101_core_tests COMMAND gd101_core_tests)

    add_executable(gd101_presentation_asset_tests tests/test_presentation_assets.cpp)
    target_link_libraries(gd101_presentation_asset_tests PRIVATE gd101_core)
    add_test(NAME gd101_presentation_asset_tests COMMAND gd101_presentation_asset_tests)

    add_executable(gd101_asset_path_tests
        tests/test_asset_paths.cpp
        src/client/AssetPaths.cpp
    )
    target_include_directories(gd101_asset_path_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/client")
    add_test(NAME gd101_asset_path_tests COMMAND gd101_asset_path_tests)

    find_package(Python3 COMPONENTS Interpreter QUIET)
    set(GD101_SOURCE_APK
        "${CMAKE_CURRENT_SOURCE_DIR}/com.robtopx.geometryjumplite_1.01-2_minAPI8(armeabi)(nodpi)_apkmirror.com.apk")
    if(Python3_Interpreter_FOUND AND EXISTS "${GD101_SOURCE_APK}")
        add_test(NAME gd101_apk_visual_audio_inventory
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_asset_inventory.py
                    ${CMAKE_CURRENT_SOURCE_DIR})
    elseif(NOT EXISTS "${GD101_SOURCE_APK}")
        message(STATUS "Source APK absent; skipping APK-only frame/audio inventory test")
    endif()
endif()

# The Cocos targets are isolated behind the Windows x64 option. Host core/CTest
# builds never evaluate these dependency checks or include engine headers.
if(GD101_BUILD_WIN64_CLIENT)
    if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "gd101_win64 requires a Windows x64 generator/toolchain.")
    endif()
    if(GD101_ENABLE_WEBP)
        message(FATAL_ERROR "WebP is not part of the audited source subset; add a pinned, licensed WebP target before enabling it.")
    endif()

    set(GD101_COCOS2DX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cocos2d-x/upstream")
    include("${CMAKE_CURRENT_SOURCE_DIR}/third_party/cocos2d-x/cmake/CocosSources.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/third_party/cocos2d-x/cmake/Dependencies.cmake")

    # The upstream Win32 project expected opaque, unbundled libraries. The
    # dependency module resolves only the exact audited packages under the prefix.
    foreach(_source IN LISTS GD101_COCOS2DX_SOURCES GD101_COCOS2DX_HEADERS
            GD101_COCOSDENSHION_SOURCES GD101_COCOSDENSHION_HEADERS)
        if(NOT EXISTS "${_source}")
            message(FATAL_ERROR "Pinned Cocos source manifest entry is missing: ${_source}")
        endif()
    endforeach()
    foreach(_source IN LISTS GD101_WIN64_CLIENT_EXTRA_SOURCES)
        if(NOT EXISTS "${_source}")
            message(FATAL_ERROR "Additional Win64 client source does not exist: ${_source}")
        endif()
    endforeach()
    if(GD101_WIN64_ASSET_DIR AND NOT IS_DIRECTORY "${GD101_WIN64_ASSET_DIR}")
        message(FATAL_ERROR "GD101_WIN64_ASSET_DIR is not a directory: ${GD101_WIN64_ASSET_DIR}")
    endif()

    set(_gd101_cocos_include_dirs
        "${GD101_COCOS2DX_ROOT}/cocos2dx"
        "${GD101_COCOS2DX_ROOT}/cocos2dx/include"
        "${GD101_COCOS2DX_ROOT}/cocos2dx/platform"
        "${GD101_COCOS2DX_ROOT}/cocos2dx/platform/win32"
        "${GD101_COCOS2DX_ROOT}/cocos2dx/kazmath/include"
        "${GD101_COCOS2DX_ROOT}/cocos2dx/support"
        "${GD101_COCOS2DX_ROOT}/cocos2dx/support/tinyxml2"
        "${GD101_COCOS2DX_ROOT}/cocos2dx/support/zip_support"
        "${GD101_COCOS2DX_ROOT}/CocosDenshion/include"
        "${GD101_COCOS2DX_ROOT}/CocosDenshion/win32"
    )
    add_library(gd101_cocos2dx STATIC
        ${GD101_COCOS2DX_SOURCES}
        ${GD101_COCOS2DX_HEADERS}
        third_party/cocos2d-x/patches/win64/CCTextureCacheThreading.h
        src/client/compat/CCImageWebpDisabled.cpp
    )
    target_include_directories(gd101_cocos2dx BEFORE PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cocos2d-x/patches/win64"
    )
    target_include_directories(gd101_cocos2dx PUBLIC ${_gd101_cocos_include_dirs})
    target_compile_definitions(gd101_cocos2dx PUBLIC
        WIN32_LEAN_AND_MEAN NOMINMAX GD101_PLATFORM_WINDOWS=1
        _CRT_SECURE_NO_WARNINGS _SCL_SECURE_NO_WARNINGS GL_GLEXT_PROTOTYPES
    )
    target_link_libraries(gd101_cocos2dx PUBLIC
        ${GD101_COCOS_EXTERNAL_TARGETS}
        ${GD101_COCOS_WIN32_SYSTEM_LIBRARIES}
    )

    add_library(gd101_cocosdenshion STATIC
        ${GD101_COCOSDENSHION_SOURCES}
        ${GD101_COCOSDENSHION_HEADERS}
    )
    target_include_directories(gd101_cocosdenshion PUBLIC ${_gd101_cocos_include_dirs})
    target_compile_definitions(gd101_cocosdenshion PUBLIC
        WIN32_LEAN_AND_MEAN NOMINMAX GD101_PLATFORM_WINDOWS=1 _CRT_SECURE_NO_WARNINGS
    )
    target_link_libraries(gd101_cocosdenshion PUBLIC gd101_cocos2dx winmm)

    add_executable(gd101_win64 WIN32
        src/client/main.cpp
        src/client/AppDelegate.cpp
        src/client/AssetPaths.cpp
        src/client/ClientScene.cpp
        ${GD101_WIN64_CLIENT_EXTRA_SOURCES}
    )
    target_include_directories(gd101_win64 PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/client"
        ${_gd101_cocos_include_dirs}
    )
    target_link_libraries(gd101_win64 PRIVATE gd101_core gd101_cocosdenshion gd101_cocos2dx)
    target_compile_definitions(gd101_win64 PRIVATE
        WIN32_LEAN_AND_MEAN NOMINMAX GD101_PLATFORM_WINDOWS=1 GD101_HAS_CLIENT_APP_SHELL=1
    )
    if(GD101_WIN64_ASSET_DIR)
        add_custom_command(TARGET gd101_win64 POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_directory
                    "${GD101_WIN64_ASSET_DIR}"
                    "$<TARGET_FILE_DIR:gd101_win64>/assets"
            COMMENT "Copying extracted/bundled game assets beside gd101_win64"
            VERBATIM
        )
    endif()
endif()
