# The Gamescope fork the nested session runs (BSD-2-Clause), from its pinned commit: meson and
# ninja run in the build environment that holds its dependencies (tools.check's build image, the
# AppImage's container), and only `src/gamescope` and the `src/gamescopereaper` it starts games through are built,
# installed side by side in `libexec/opensu`, where the fork finds its reaper.
#
# OPENSU_GAMESCOPE_MESON_OPTIONS adds meson options for a distribution that lacks some of its
# dependencies (-Dforce_fallback_for=...); OPENSU_GAMESCOPE_JOBS caps the fork's ninja, which the
# outer build's job count does not reach (0: ninja's default).

set(OPENSU_GAMESCOPE_MESON_OPTIONS "" CACHE STRING "Extra meson options for the Gamescope fork")
set(OPENSU_GAMESCOPE_JOBS 0 CACHE STRING "Compilers the Gamescope fork's ninja runs at once")

foreach(tool meson ninja glslangValidator)
    find_program(OPENSU_GAMESCOPE_${tool} ${tool})
    if(NOT OPENSU_GAMESCOPE_${tool})
        message(FATAL_ERROR "The Gamescope fork needs ${tool} and Gamescope's build dependencies "
            "(Fedora: `sudo dnf builddep gamescope`); tools.check's build image has them.")
    endif()
endforeach()

set(root "${CMAKE_BINARY_DIR}/gamescope")
set(built "${root}/build/src/gamescope")
set(reaper "${root}/build/src/gamescopereaper")
separate_arguments(extra_meson_options UNIX_COMMAND "${OPENSU_GAMESCOPE_MESON_OPTIONS}")
set(jobs "")
if(OPENSU_GAMESCOPE_JOBS GREATER 0)
    set(jobs -j "${OPENSU_GAMESCOPE_JOBS}")
endif()
set(compilers "${CMAKE_COMMAND}" -E env "CC=${CMAKE_C_COMPILER}" "CXX=${CMAKE_CXX_COMPILER}")

opensu_pinned_source("${root}/source"
    REPOSITORY "${OPENSU_GAMESCOPE_REPOSITORY}"
    COMMIT "${OPENSU_GAMESCOPE_COMMIT}"
    RECURSE MESON "${OPENSU_GAMESCOPE_meson}"
    # libdisplay-info's tests' optional edid-decode, from git.linuxtv.org.
    SKIP_WRAPS v4l-utils)
ExternalProject_Add(opensu_gamescope
    SOURCE_DIR "${root}/source"
    BINARY_DIR "${root}/build"
    CONFIGURE_COMMAND ${compilers} "${OPENSU_GAMESCOPE_meson}" setup "${root}/build"
        "${root}/source" --buildtype=release -Denable_gamescope_wsi_layer=false
        -Dinput_emulation=enabled -Denable_tests=false -Denable_openvr_support=false
        ${extra_meson_options}
    BUILD_COMMAND ${compilers} "${OPENSU_GAMESCOPE_ninja}" -C "${root}/build" ${jobs} src/gamescope
        src/gamescopereaper
    BUILD_BYPRODUCTS "${built}" "${reaper}"
    INSTALL_COMMAND ""
    USES_TERMINAL_CONFIGURE ON
    USES_TERMINAL_BUILD ON
)

file(CONFIGURE OUTPUT "${root}/OpenSUGamescopeConfig.cmake" @ONLY CONTENT [=[
# The Gamescope fork from openSU's shared third-party prefix, at the commit openSU pins.
get_filename_component(_opensu_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(OpenSUGamescope_COMMIT "@OPENSU_GAMESCOPE_COMMIT@")
set(OpenSUGamescope_EXECUTABLE "${_opensu_prefix}/libexec/opensu/gamescope")
set(OpenSUGamescope_REAPER "${_opensu_prefix}/libexec/opensu/gamescopereaper")
unset(_opensu_prefix)
]=])
install(PROGRAMS "${built}" "${reaper}" DESTINATION libexec/opensu)
install(FILES "${root}/OpenSUGamescopeConfig.cmake" DESTINATION lib/cmake/OpenSUGamescope)
