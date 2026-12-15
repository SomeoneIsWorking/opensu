# The Gamescope fork's private Wayland protocols, from the shared third-party prefix
# (cmake/thirdparty/GamescopeProtocols.cmake, built by `tools.check deps`), built on Wayland.cmake.
# Linux's alone.

include(ThirdParty)
include(Wayland)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    opensu_require_thirdparty(OpenSUGamescopeProtocols "${OPENSU_GAMESCOPE_COMMIT}")
endif()

# opensu_add_gamescope_protocols(<target> <name>...) builds the client code of each named
# Gamescope protocol (gamescope-windows, ...) into the static library <target>.
function(opensu_add_gamescope_protocols target)
    list(TRANSFORM ARGN PREPEND "${OpenSUGamescopeProtocols_XML_DIR}/" OUTPUT_VARIABLE files)
    list(TRANSFORM files APPEND ".xml")
    opensu_add_wayland_client(${target} ${files})
endfunction()
