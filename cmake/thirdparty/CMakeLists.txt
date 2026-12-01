# The third-party code Painted Wall builds against or ships, each from its pinned commit, installed into
# one prefix outside every Painted Wall build tree: PyroWave with Granite, librashader, Opus (Android),
# the Gamescope and xdg-dbus-proxy forks (Linux), Gamescope's framegen library (Linux, Android), the SDL fork (Linux) and libzt. tools/check
# (`thirdparty.py`) configures this with the compilers or toolchain a Painted Wall tree uses and installs
# it under a directory named for those, the build image and these files, so each revision,
# toolchain and image is built once. Each installs a CMake package:
# `find_package(PaintedWallPyroWave)`, `PaintedWallLibrashader`, `PaintedWallOpus`, `PaintedWallGamescope`,
# `PaintedWallDBusProxy`, `PaintedWallFrameGen`, `PaintedWallSDL` and `PaintedWallLibzt`.
cmake_minimum_required(VERSION 3.28)
project(paintedwall_thirdparty LANGUAGES C CXX)

include(ExternalProject)
include("${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty.cmake")
find_package(Git REQUIRED)
include("${CMAKE_CURRENT_SOURCE_DIR}/PinnedSource.cmake")

include("${CMAKE_CURRENT_SOURCE_DIR}/PyroWave.cmake")
if(ANDROID)
    include("${CMAKE_CURRENT_SOURCE_DIR}/Opus.cmake")
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include("${CMAKE_CURRENT_SOURCE_DIR}/Gamescope.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/DBusProxy.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/SDL.cmake")
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR ANDROID)
    include("${CMAKE_CURRENT_SOURCE_DIR}/FrameGen.cmake")
endif()
include("${CMAKE_CURRENT_SOURCE_DIR}/Librashader.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/Libzt.cmake")
