cmake_minimum_required(VERSION 3.28)
project(opensu LANGUAGES C CXX)
# The macOS overlay hosts a Wine game's layers through AppKit (src/app/game_overlay_layer_host.mm).
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The name the player sees; tools.package reads this line too.
set(OPENSU_DISPLAY_NAME "openSU")
add_compile_definitions(OPENSU_DISPLAY_NAME="${OPENSU_DISPLAY_NAME}")

find_package(Threads REQUIRED)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(MissingPackage)

# What this tree builds: the shell (openSU, its runner, browser, input method and pad service, and
# the tests), or `os`, opensu-os's programs alone (opensu-input-method and opensu-pads), without the
# shell's dependencies (opensu-os builds them on its own).
set(opensu_products shell os)
set(OPENSU_PRODUCT shell CACHE STRING "What to build: ${opensu_products}")
set_property(CACHE OPENSU_PRODUCT PROPERTY STRINGS ${opensu_products})
if(NOT OPENSU_PRODUCT IN_LIST opensu_products)
    message(FATAL_ERROR "OPENSU_PRODUCT is ${OPENSU_PRODUCT}; it is one of ${opensu_products}")
endif()
# The rest of the CMake file it stands in is the shell's alone: another product stops reading there.
macro(opensu_shell_part)
    if(NOT OPENSU_PRODUCT STREQUAL "shell")
        return()
    endif()
endmacro()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# A macOS install is the inside of openSU.app, its prefix the bundle's Contents: the executables in
# MacOS, the assets in Resources, librashader and the Vulkan loader in Frameworks. Set before any
# project includes GNUInstallDirs, in the build tree as installed.
if(APPLE)
    set(CMAKE_INSTALL_BINDIR "MacOS" CACHE PATH "Executables in openSU.app/Contents")
    set(CMAKE_INSTALL_DATADIR "Resources" CACHE PATH "Assets in openSU.app/Contents")
    set(CMAKE_INSTALL_LIBDIR "Frameworks" CACHE PATH "Libraries in openSU.app/Contents")
    set(CMAKE_INSTALL_RPATH "@executable_path/../Frameworks")
endif()

find_package(PkgConfig REQUIRED)
# SDL3 gives both products their window and input; gpu2d draws on it.
include(SDL)
pkg_check_modules(SDL3 IMPORTED_TARGET GLOBAL sdl3>=3.2)
if(NOT SDL3_FOUND)
    opensu_missing_package("openSU needs SDL3"
        OTHERWISE "on Ubuntu 24.04, which packages no SDL3, build it as packaging/appimage/Containerfile does"
        FEDORA SDL3-devel)
endif()

# nlohmann/json parses and writes every JSON file and reply openSU handles.
find_package(nlohmann_json 3 QUIET)
if(NOT nlohmann_json_FOUND)
    opensu_missing_package("openSU needs nlohmann/json 3"
        FEDORA json-devel DEBIAN nlohmann-json3-dev)
endif()

include(GNUInstallDirs)
include(Warnings)
include(Wayland)
include(ShellDependencies)

set(LUCENT_BUILD_ONLINE OFF CACHE BOOL "openSU plays online over Lucent's transport")
set(LUCENT_BUILD_WINE_PREFIX ON)
# Lucent is the project logger, keeps saves in place in a Wine prefix and, in the shell, owns the online transport (`lucent::online`).
# Shared, not vendored.
set(LUCENT_ROOT "$ENV{HOME}/repo/lucent" CACHE PATH "Shared Lucent checkout")

add_subdirectory("${LUCENT_ROOT}" "${CMAKE_BINARY_DIR}/lucent" EXCLUDE_FROM_ALL)

# gpu2d draws the shell on SDL3 GPU and decodes, resizes and encodes images. Shared, not vendored;
# it also provides gpu2d_compile_shaders.
set(GPU2D_ROOT "$ENV{HOME}/repo/gpu2d" CACHE PATH "Shared gpu2d checkout")

add_subdirectory("${GPU2D_ROOT}" "${CMAKE_BINARY_DIR}/gpu2d" EXCLUDE_FROM_ALL)

add_subdirectory(src)
if(NOT ANDROID AND NOT IOS)
    add_subdirectory(sdk/plugin)
    add_subdirectory(sdk/port)
    add_subdirectory(plugins/epic)
endif()
opensu_shell_part()
add_subdirectory(extension)
if(TARGET opensu_gamescope)
    add_dependencies(opensu opensu_gamescope)
endif()
if(TARGET opensu_dbus_proxy)
    add_dependencies(opensu opensu_dbus_proxy)
endif()

# What `cmake --install` takes, without the tests; librashader is loaded at run time, so no program depends on it.
add_custom_target(opensu_installed)
foreach(part IN ITEMS opensu opensu-retro opensu-browser opensu-pads opensu-input-method opensu_librashader
        opensu_signin_xpi)
    if(TARGET ${part})
        add_dependencies(opensu_installed ${part})
    endif()
endforeach()

enable_testing()
add_subdirectory(tests)