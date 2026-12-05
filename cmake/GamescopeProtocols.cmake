# The Gamescope fork's private Wayland protocols, from the shared third-party prefix
# (cmake/thirdparty/GamescopeProtocols.cmake, built by `tools.check deps`), as client code: Linux's alone.

include(ThirdParty)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    paintedwall_require_thirdparty(PaintedWallGamescopeProtocols "${PAINTEDWALL_GAMESCOPE_COMMIT}")
    find_program(PAINTEDWALL_WAYLAND_SCANNER wayland-scanner)
    if(NOT PAINTEDWALL_WAYLAND_SCANNER)
        paintedwall_missing_package("Painted Wall needs wayland-scanner to speak to the game stage"
            FEDORA wayland-devel DEBIAN libwayland-bin)
    endif()
    pkg_check_modules(WAYLAND_CLIENT IMPORTED_TARGET GLOBAL wayland-client)
    if(NOT WAYLAND_CLIENT_FOUND)
        paintedwall_missing_package("Painted Wall needs libwayland-client to speak to the game stage"
            FEDORA wayland-devel DEBIAN libwayland-dev)
    endif()
endif()

# paintedwall_add_gamescope_protocols(<target> <name>...) builds the client code of each named
# protocol (gamescope-windows, ...) into the static library <target>.
function(paintedwall_add_gamescope_protocols target)
    set(dir "${CMAKE_CURRENT_BINARY_DIR}/${target}")
    set(sources "")
    foreach(name IN LISTS ARGN)
        set(xml "${PaintedWallGamescopeProtocols_XML_DIR}/${name}.xml")
        add_custom_command(OUTPUT "${dir}/${name}-client-protocol.h" "${dir}/${name}-protocol.c"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${dir}"
            COMMAND "${PAINTEDWALL_WAYLAND_SCANNER}" client-header "${xml}" "${dir}/${name}-client-protocol.h"
            COMMAND "${PAINTEDWALL_WAYLAND_SCANNER}" private-code "${xml}" "${dir}/${name}-protocol.c"
            DEPENDS "${xml}"
            COMMENT "Generating the ${name} client"
            VERBATIM)
        list(APPEND sources "${dir}/${name}-client-protocol.h" "${dir}/${name}-protocol.c")
    endforeach()
    add_library(${target} STATIC ${sources})
    target_include_directories(${target} SYSTEM PUBLIC "${dir}")
    target_link_libraries(${target} PUBLIC PkgConfig::WAYLAND_CLIENT)
endfunction()
