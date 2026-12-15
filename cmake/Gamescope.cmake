# The Gamescope fork the nested session runs.
#
# Stock Gamescope answers every close request from the host compositor with SIGTERM, so
# Alt+F4 in KDE ends the whole session. The fork adds --close-focused-window, which sends
# the close to the focused game instead. It is built once per pinned commit and build image in the
# shared third-party prefix (cmake/thirdparty, built by `tools.check deps`) and found here as
# `find_package(OpenSUGamescope)`; a tree only copies the binary.
#
# Layout: the binary is staged at <build>/<libexecdir>/opensu/gamescope, which is where the
# running build-tree executable looks (<exe dir>/../<libexecdir>/opensu/gamescope), and it is
# installed to <prefix>/<libexecdir>/opensu/gamescope, where an installed opensu looks.

include(GNUInstallDirs)
include(ThirdParty)

option(OPENSU_BUILD_GAMESCOPE
    "Stage the pinned Gamescope fork the nested session runs. OFF only for development of \
the rest of opensu: the nested session then refuses to start" ON)

# Where the running opensu finds the binary, relative to the directory above its own.
set(OPENSU_GAMESCOPE_RELATIVE "${CMAKE_INSTALL_LIBEXECDIR}/opensu/gamescope")

function(opensu_add_gamescope)
    opensu_require_thirdparty(OpenSUGamescope "${OPENSU_GAMESCOPE_COMMIT}" OPENSU_BUILD_GAMESCOPE)
    set(staged "${CMAKE_BINARY_DIR}/${OPENSU_GAMESCOPE_RELATIVE}")
    # The reaper Gamescope starts each child through, found beside it.
    get_filename_component(stagedDir "${staged}" DIRECTORY)
    set(reaper "${stagedDir}/gamescopereaper")
    add_custom_command(OUTPUT "${staged}" "${reaper}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${OpenSUGamescope_EXECUTABLE}" "${staged}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${OpenSUGamescope_REAPER}" "${reaper}"
        COMMAND "${CMAKE_COMMAND}" "-DBINARY=${staged}"
            -P "${CMAKE_SOURCE_DIR}/cmake/GamescopeLddCheck.cmake"
        DEPENDS "${OpenSUGamescope_EXECUTABLE}" "${OpenSUGamescope_REAPER}"
            "${CMAKE_SOURCE_DIR}/cmake/GamescopeLddCheck.cmake"
        COMMENT "Staging Gamescope"
        VERBATIM)
    add_custom_target(opensu_gamescope DEPENDS "${staged}" "${reaper}")

    install(PROGRAMS "${staged}" "${reaper}" DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}/opensu")
endfunction()
