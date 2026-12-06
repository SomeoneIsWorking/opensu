# The Gamescope fork the nested session runs (BSD-2-Clause), from its pinned commit: meson and
# ninja run in the build environment that holds its dependencies (tools.check's build image, the
# AppImage's container), and only `src/gamescope` is built, installed at `libexec/paintedwall/gamescope`.
#
# PAINTEDWALL_GAMESCOPE_MESON_OPTIONS adds meson options for a distribution that lacks some of its
# dependencies (-Dforce_fallback_for=...); PAINTEDWALL_GAMESCOPE_JOBS caps the fork's ninja, which the
# outer build's job count does not reach (0: ninja's default).

set(PAINTEDWALL_GAMESCOPE_MESON_OPTIONS "" CACHE STRING "Extra meson options for the Gamescope fork")
set(PAINTEDWALL_GAMESCOPE_JOBS 0 CACHE STRING "Compilers the Gamescope fork's ninja runs at once")

foreach(tool meson ninja glslangValidator)
    find_program(PAINTEDWALL_GAMESCOPE_${tool} ${tool})
    if(NOT PAINTEDWALL_GAMESCOPE_${tool})
        message(FATAL_ERROR "The Gamescope fork needs ${tool} and Gamescope's build dependencies "
            "(Fedora: `sudo dnf builddep gamescope`); tools.check's build image has them.")
    endif()
endforeach()

set(root "${CMAKE_BINARY_DIR}/gamescope")
set(built "${root}/build/src/gamescope")
separate_arguments(extra_meson_options UNIX_COMMAND "${PAINTEDWALL_GAMESCOPE_MESON_OPTIONS}")
set(jobs "")
if(PAINTEDWALL_GAMESCOPE_JOBS GREATER 0)
    set(jobs -j "${PAINTEDWALL_GAMESCOPE_JOBS}")
endif()
set(compilers "${CMAKE_COMMAND}" -E env "CC=${CMAKE_C_COMPILER}" "CXX=${CMAKE_CXX_COMPILER}")

paintedwall_pinned_source("${root}/source"
    REPOSITORY "${PAINTEDWALL_GAMESCOPE_REPOSITORY}"
    COMMIT "${PAINTEDWALL_GAMESCOPE_COMMIT}"
    RECURSE MESON "${PAINTEDWALL_GAMESCOPE_meson}")
ExternalProject_Add(paintedwall_gamescope
    SOURCE_DIR "${root}/source"
    BINARY_DIR "${root}/build"
    CONFIGURE_COMMAND ${compilers} "${PAINTEDWALL_GAMESCOPE_meson}" setup "${root}/build"
        "${root}/source" --buildtype=release -Denable_gamescope_wsi_layer=false
        -Dinput_emulation=enabled -Denable_tests=false -Denable_openvr_support=false
        ${extra_meson_options}
    BUILD_COMMAND ${compilers} "${PAINTEDWALL_GAMESCOPE_ninja}" -C "${root}/build" ${jobs} src/gamescope
    BUILD_BYPRODUCTS "${built}"
    INSTALL_COMMAND ""
    USES_TERMINAL_CONFIGURE ON
    USES_TERMINAL_BUILD ON
)

file(CONFIGURE OUTPUT "${root}/PaintedWallGamescopeConfig.cmake" @ONLY CONTENT [=[
# The Gamescope fork from Painted Wall's shared third-party prefix, at the commit Painted Wall pins.
get_filename_component(_paintedwall_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(PaintedWallGamescope_COMMIT "@PAINTEDWALL_GAMESCOPE_COMMIT@")
set(PaintedWallGamescope_EXECUTABLE "${_paintedwall_prefix}/libexec/paintedwall/gamescope")
unset(_paintedwall_prefix)
]=])
install(PROGRAMS "${built}" DESTINATION libexec/paintedwall)
install(FILES "${root}/PaintedWallGamescopeConfig.cmake" DESTINATION lib/cmake/PaintedWallGamescope)
