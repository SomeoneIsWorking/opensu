# The third-party code openSU builds against or ships, each from its pinned commit, one component
# (OPENSU_THIRDPARTY_COMPONENT) per prefix outside every openSU build tree: PyroWave with
# Granite, librashader, Opus (Android), the Gamescope and xdg-dbus-proxy forks (Linux), Gamescope's
# private protocols (Linux), its framegen library (Linux, Android), the SDL fork (Linux) and libzt.
# tools/check (`thirdparty.py`) picks the components a platform builds, configures each with the
# compilers or toolchain an openSU tree uses and installs it under a directory named for those,
# the build image, its file and its pins, so each revision, toolchain and image is built once. Each
# installs a CMake package: `find_package(OpenSUPyroWave)`, `OpenSULibrashader`,
# `OpenSUOpus`, `OpenSUGamescope`, `OpenSUGamescopeProtocols`, `OpenSUDBusProxy`,
# `OpenSUFrameGen`, `OpenSUSDL` and `OpenSULibzt`.
cmake_minimum_required(VERSION 3.28)
project(opensu_thirdparty LANGUAGES C CXX)

include(ExternalProject)
include("${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty.cmake")
find_package(Git REQUIRED)
include("${CMAKE_CURRENT_SOURCE_DIR}/PinnedSource.cmake")

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${OPENSU_THIRDPARTY_COMPONENT}.cmake")
    message(FATAL_ERROR "OPENSU_THIRDPARTY_COMPONENT names no cmake/thirdparty file: "
        "'${OPENSU_THIRDPARTY_COMPONENT}'")
endif()
include("${CMAKE_CURRENT_SOURCE_DIR}/${OPENSU_THIRDPARTY_COMPONENT}.cmake")
