# librashader, which runs libretro slang shader presets in paintedwall-retro: the pinned fork's C API
# from the shared third-party prefix (cmake/thirdparty, built by `tools.check deps`), found as
# `find_package(PaintedWallLibrashader)` and staged where the runner loads it at run time,
# `<prefix>/<libdir>/paintedwall/librashader.so` (`.dll` on Windows, `Contents/Frameworks/librashader.dylib`
# in the macOS app, `Config::librashader`), in the build tree as installed; an Android build packages
# it beside the runner as librashader.so. Its C header librashader.h is MIT and comes from the same
# commit, checked by SHA-256.
#
# PAINTEDWALL_BUILD_LIBRASHADER=OFF builds without it: the runner then refuses every shader preset with
# the reason.

include(FetchContent)
include(GNUInstallDirs)
include(ThirdParty)

option(PAINTEDWALL_BUILD_LIBRASHADER
    "Use the pinned librashader fork that runs shader presets. OFF builds paintedwall-retro without \
it: a shader preset is then refused" ON)

set(PAINTEDWALL_LIBRASHADER_HEADER_SHA256
    "5d478897c391af3f60015810b67785ae1a286d262a845485276e36ded9f21e62")

# Where the runner finds the library, relative to the directory above its own: Painted Wall's own
# folder in the library directory, or the app bundle's Frameworks on macOS.
if(APPLE)
    set(PAINTEDWALL_LIBRASHADER_DIR "${CMAKE_INSTALL_LIBDIR}")
else()
    set(PAINTEDWALL_LIBRASHADER_DIR "${CMAKE_INSTALL_LIBDIR}/paintedwall")
endif()
set(PAINTEDWALL_LIBRASHADER_RELATIVE
    "${PAINTEDWALL_LIBRASHADER_DIR}/librashader${CMAKE_SHARED_LIBRARY_SUFFIX}")

FetchContent_Declare(librashader_header
    URL "https://raw.githubusercontent.com/SomeoneIsWorking/librashader/${PAINTEDWALL_LIBRASHADER_COMMIT}/include/librashader.h"
    URL_HASH "SHA256=${PAINTEDWALL_LIBRASHADER_HEADER_SHA256}"
    DOWNLOAD_NO_EXTRACT TRUE
    SOURCE_SUBDIR "no-cmake"
)
FetchContent_MakeAvailable(librashader_header)
add_library(paintedwall_librashader_header INTERFACE)
add_library(paintedwall::librashader_header ALIAS paintedwall_librashader_header)
target_include_directories(paintedwall_librashader_header SYSTEM INTERFACE
    "${librashader_header_SOURCE_DIR}")

function(paintedwall_add_librashader)
    paintedwall_require_thirdparty(PaintedWallLibrashader "${PAINTEDWALL_LIBRASHADER_COMMIT}"
        PAINTEDWALL_BUILD_LIBRASHADER)
    set(staged "${CMAKE_BINARY_DIR}/${PAINTEDWALL_LIBRASHADER_RELATIVE}")
    add_custom_command(OUTPUT "${staged}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PaintedWallLibrashader_LIBRARY}" "${staged}"
        DEPENDS "${PaintedWallLibrashader_LIBRARY}"
        COMMENT "Staging librashader"
        VERBATIM)
    add_custom_target(paintedwall_librashader ALL DEPENDS "${staged}")
    install(FILES "${staged}" DESTINATION "${PAINTEDWALL_LIBRASHADER_DIR}")
endfunction()

if(PAINTEDWALL_BUILD_LIBRASHADER)
    paintedwall_add_librashader()
endif()
