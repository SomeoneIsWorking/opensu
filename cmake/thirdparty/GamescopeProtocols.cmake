# The Gamescope fork's private Wayland protocols openSU speaks to the stage, from the commit
# openSU pins for Gamescope: only their XML, which an openSU tree generates client code from.

set(root "${CMAKE_BINARY_DIR}/gamescope-protocols")

opensu_pinned_source("${root}/source"
    REPOSITORY "${OPENSU_GAMESCOPE_REPOSITORY}"
    COMMIT "${OPENSU_GAMESCOPE_COMMIT}")

file(CONFIGURE OUTPUT "${root}/OpenSUGamescopeProtocolsConfig.cmake" @ONLY CONTENT [=[
# The Gamescope fork's protocols from openSU's shared third-party prefix, at the commit openSU
# pins.
get_filename_component(_opensu_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(OpenSUGamescopeProtocols_COMMIT "@OPENSU_GAMESCOPE_COMMIT@")
set(OpenSUGamescopeProtocols_XML_DIR "${_opensu_prefix}/share/opensu/gamescope-protocols")
unset(_opensu_prefix)
]=])
install(FILES "${root}/source/protocol/gamescope-windows.xml"
    "${root}/source/protocol/gamescope-control.xml"
    "${root}/source/protocol/gamescope-input-method.xml"
    DESTINATION share/opensu/gamescope-protocols)
install(FILES "${root}/source/LICENSE" DESTINATION share/licenses/gamescope-protocols)
install(FILES "${root}/OpenSUGamescopeProtocolsConfig.cmake"
    DESTINATION lib/cmake/OpenSUGamescopeProtocols)
