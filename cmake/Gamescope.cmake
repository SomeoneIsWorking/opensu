# The Gamescope fork the nested session runs.
#
# Stock Gamescope answers every close request from the host compositor with SIGTERM, so
# Alt+F4 in KDE ends the whole session. The fork adds --close-focused-window, which sends
# the close to the focused game instead. It is built once per pinned commit and build image in the
# shared third-party prefix (cmake/thirdparty, built by `tools.check deps`) and found here as
# `find_package(PaintedWallGamescope)`; a tree only copies the binary.
#
# Layout: the binary is staged at <build>/<libexecdir>/paintedwall/gamescope, which is where the
# running build-tree executable looks (<exe dir>/../<libexecdir>/paintedwall/gamescope), and it is
# installed to <prefix>/<libexecdir>/paintedwall/gamescope, where an installed paintedwall looks.

include(GNUInstallDirs)
include(ThirdParty)

option(PAINTEDWALL_BUILD_GAMESCOPE
    "Stage the pinned Gamescope fork the nested session runs. OFF only for development of \
the rest of paintedwall: the nested session then refuses to start" ON)

# Where the running paintedwall finds the binary, relative to the directory above its own.
set(PAINTEDWALL_GAMESCOPE_RELATIVE "${CMAKE_INSTALL_LIBEXECDIR}/paintedwall/gamescope")

function(paintedwall_add_gamescope)
    paintedwall_require_thirdparty(PaintedWallGamescope "${PAINTEDWALL_GAMESCOPE_COMMIT}" PAINTEDWALL_BUILD_GAMESCOPE)
    set(staged "${CMAKE_BINARY_DIR}/${PAINTEDWALL_GAMESCOPE_RELATIVE}")
    add_custom_command(OUTPUT "${staged}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PaintedWallGamescope_EXECUTABLE}" "${staged}"
        COMMAND "${CMAKE_COMMAND}" "-DBINARY=${staged}"
            -P "${CMAKE_SOURCE_DIR}/cmake/GamescopeLddCheck.cmake"
        DEPENDS "${PaintedWallGamescope_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/cmake/GamescopeLddCheck.cmake"
        COMMENT "Staging Gamescope"
        VERBATIM)
    add_custom_target(paintedwall_gamescope DEPENDS "${staged}")

    install(PROGRAMS "${staged}" DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}/paintedwall")
endfunction()
