# The shell's dependencies: everything openSU's shell, runner, browser and their tests need that
# opensu-os's programs do not. An `os` build (OPENSU_PRODUCT) reads none of it.
opensu_shell_part()

# nanosvg rasterises the shipped icons: the distribution's package or a checkout.
set(NANOSVG_ROOT "$ENV{HOME}/dev/nanosvg" CACHE PATH "nanosvg checkout")
find_path(NANOSVG_INCLUDE_DIR nanosvg.h
    PATH_SUFFIXES nanosvg PATHS "${NANOSVG_ROOT}/src")
if(NOT NANOSVG_INCLUDE_DIR)
    opensu_missing_package("openSU needs nanosvg to draw its icons"
        FEDORA nanosvg-devel DEBIAN libnanosvg-dev
        OTHERWISE "clone https://github.com/memononen/nanosvg to ${NANOSVG_ROOT}")
endif()
# Its implementation is compiled from a file in the build tree, so openSU's lint, which covers src/
# and tests/, does not analyse nanosvg's code.
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/nanosvg/nanosvg_implementation.c" CONTENT
    "#define NANOSVG_IMPLEMENTATION\n#include <nanosvg.h>\n#define NANOSVGRAST_IMPLEMENTATION\n#include <nanosvgrast.h>\n")
add_library(opensu_nanosvg STATIC "${CMAKE_BINARY_DIR}/nanosvg/nanosvg_implementation.c")
add_library(opensu::nanosvg ALIAS opensu_nanosvg)
target_include_directories(opensu_nanosvg SYSTEM PUBLIC "${NANOSVG_INCLUDE_DIR}")
if(NOT WIN32 AND NOT APPLE)
    target_link_libraries(opensu_nanosvg PRIVATE m)
endif()

# zlib inflates the zips opensu reads.
find_package(ZLIB REQUIRED)

# SDL3's sound plays the shell's UI sounds, which libvorbisfile decodes; with Vulkan it draws
# opensu-retro.
pkg_check_modules(VORBISFILE IMPORTED_TARGET GLOBAL vorbisfile)
# The Vulkan loader: pkg-config's on the desktop, the NDK sysroot's on Android.
add_library(opensu_vulkan INTERFACE)
add_library(opensu::vulkan ALIAS opensu_vulkan)
if(ANDROID)
    find_package(Vulkan REQUIRED)
    target_link_libraries(opensu_vulkan INTERFACE Vulkan::Vulkan)
    set(VULKAN_FOUND TRUE)
else()
    pkg_check_modules(VULKAN IMPORTED_TARGET GLOBAL vulkan)
    if(VULKAN_FOUND)
        target_link_libraries(opensu_vulkan INTERFACE PkgConfig::VULKAN)
    endif()
endif()
if(NOT VULKAN_FOUND OR NOT VORBISFILE_FOUND)
    opensu_missing_package("openSU needs the Vulkan loader and libvorbisfile"
        FEDORA "vulkan-loader-devel libvorbis-devel"
        DEBIAN "libvulkan-dev libvorbis-dev")
endif()

# libcrypto decrypts the Switch game files whose own title and icon a Switch tile shows.
find_package(OpenSSL 3.0 COMPONENTS Crypto)
if(NOT OPENSSL_FOUND)
    opensu_missing_package("openSU needs libcrypto (OpenSSL 3)"
        FEDORA openssl-devel DEBIAN libssl-dev)
endif()

# SQLite reads Lutris's game list (`library/lutris_games`) for Add a game's import.
pkg_check_modules(SQLITE3 IMPORTED_TARGET GLOBAL sqlite3)
if(NOT SQLITE3_FOUND)
    opensu_missing_package("openSU needs SQLite 3"
        FEDORA sqlite-devel DEBIAN libsqlite3-dev)
endif()

# Play online goes over Lucent's transport, with an embedded ZeroTier node beside the direct path.
set(LUCENT_BUILD_ONLINE ON CACHE BOOL "openSU plays online over Lucent's transport" FORCE)
include(ZeroTier)

# The Gamescope fork the nested session runs; the running binary looks for it by the
# relative path below, in the build tree and installed alike. Gamescope, the session and X11 are
# Linux's alone.
include(Gamescope)
include(GamescopeProtocols)
include(DBusProxy)
include(Lua)
include(Libretro)
include(Rcheevos)
include(Chdr)
include(Librashader)
include(PyroWave)
include(Opus)
include(FrameGen)
include(Windowed)
if(OPENSU_BUILD_GAMESCOPE AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    opensu_add_gamescope()
endif()
if(OPENSU_BUILD_DBUS_PROXY AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    opensu_add_dbus_proxy()
endif()
