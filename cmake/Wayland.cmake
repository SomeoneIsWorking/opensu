# Wayland client code: the client library, wayland-scanner and the desktop's standard protocols from
# the system's wayland-protocols, built into a static library per use (`opensu_add_wayland_client`).
# Linux's alone.

include_guard(GLOBAL)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_program(OPENSU_WAYLAND_SCANNER wayland-scanner)
    if(NOT OPENSU_WAYLAND_SCANNER)
        opensu_missing_package("openSU needs wayland-scanner to speak Wayland"
            FEDORA wayland-devel DEBIAN libwayland-bin)
    endif()
    pkg_check_modules(WAYLAND_CLIENT IMPORTED_TARGET GLOBAL wayland-client)
    if(NOT WAYLAND_CLIENT_FOUND)
        opensu_missing_package("openSU needs libwayland-client to speak Wayland"
            FEDORA wayland-devel DEBIAN libwayland-dev)
    endif()
    pkg_get_variable(OPENSU_WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
    if(NOT OPENSU_WAYLAND_PROTOCOLS_DIR)
        opensu_missing_package("openSU needs wayland-protocols for the desktop's protocols"
            FEDORA wayland-protocols-devel DEBIAN wayland-protocols ARCH wayland-protocols)
    endif()
endif()

# opensu_add_wayland_client(<target> <xml>...) builds the client code of each protocol file into
# the static library <target>.
function(opensu_add_wayland_client target)
    set(dir "${CMAKE_CURRENT_BINARY_DIR}/${target}")
    set(sources "")
    foreach(xml IN LISTS ARGN)
        get_filename_component(name "${xml}" NAME_WE)
        add_custom_command(OUTPUT "${dir}/${name}-client-protocol.h" "${dir}/${name}-protocol.c"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${dir}"
            COMMAND "${OPENSU_WAYLAND_SCANNER}" client-header "${xml}" "${dir}/${name}-client-protocol.h"
            COMMAND "${OPENSU_WAYLAND_SCANNER}" private-code "${xml}" "${dir}/${name}-protocol.c"
            DEPENDS "${xml}"
            COMMENT "Generating the ${name} client"
            VERBATIM)
        list(APPEND sources "${dir}/${name}-client-protocol.h" "${dir}/${name}-protocol.c")
    endforeach()
    add_library(${target} STATIC ${sources})
    target_include_directories(${target} SYSTEM PUBLIC "${dir}")
    target_link_libraries(${target} PUBLIC PkgConfig::WAYLAND_CLIENT)
endfunction()
