# The third-party code Painted Wall builds against or ships, each from its pinned commit, one component
# (PAINTEDWALL_THIRDPARTY_COMPONENT) per prefix outside every Painted Wall build tree: PyroWave with
# Granite, librashader, Opus (Android), the Gamescope and xdg-dbus-proxy forks (Linux), Gamescope's
# private protocols (Linux), its framegen library (Linux, Android), the SDL fork (Linux) and libzt.
# tools/check (`thirdparty.py`) picks the components a platform builds, configures each with the
# compilers or toolchain a Painted Wall tree uses and installs it under a directory named for those,
# the build image, its file and its pins, so each revision, toolchain and image is built once. Each
# installs a CMake package: `find_package(PaintedWallPyroWave)`, `PaintedWallLibrashader`,
# `PaintedWallOpus`, `PaintedWallGamescope`, `PaintedWallGamescopeProtocols`, `PaintedWallDBusProxy`,
# `PaintedWallFrameGen`, `PaintedWallSDL` and `PaintedWallLibzt`.
cmake_minimum_required(VERSION 3.28)
project(paintedwall_thirdparty LANGUAGES C CXX)

include(ExternalProject)
include("${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty.cmake")
find_package(Git REQUIRED)
include("${CMAKE_CURRENT_SOURCE_DIR}/PinnedSource.cmake")

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${PAINTEDWALL_THIRDPARTY_COMPONENT}.cmake")
    message(FATAL_ERROR "PAINTEDWALL_THIRDPARTY_COMPONENT names no cmake/thirdparty file: "
        "'${PAINTEDWALL_THIRDPARTY_COMPONENT}'")
endif()
include("${CMAKE_CURRENT_SOURCE_DIR}/${PAINTEDWALL_THIRDPARTY_COMPONENT}.cmake")
