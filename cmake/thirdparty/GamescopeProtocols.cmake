# The Gamescope fork's private Wayland protocols Painted Wall speaks to the stage, from the commit
# Painted Wall pins for Gamescope: only their XML, which a Painted Wall tree generates client code from.

set(root "${CMAKE_BINARY_DIR}/gamescope-protocols")

paintedwall_pinned_source("${root}/source"
    REPOSITORY "${PAINTEDWALL_GAMESCOPE_REPOSITORY}"
    COMMIT "${PAINTEDWALL_GAMESCOPE_COMMIT}")

file(CONFIGURE OUTPUT "${root}/PaintedWallGamescopeProtocolsConfig.cmake" @ONLY CONTENT [=[
# The Gamescope fork's protocols from Painted Wall's shared third-party prefix, at the commit Painted
# Wall pins.
get_filename_component(_paintedwall_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(PaintedWallGamescopeProtocols_COMMIT "@PAINTEDWALL_GAMESCOPE_COMMIT@")
set(PaintedWallGamescopeProtocols_XML_DIR "${_paintedwall_prefix}/share/paintedwall/gamescope-protocols")
unset(_paintedwall_prefix)
]=])
install(FILES "${root}/source/protocol/gamescope-windows.xml"
    DESTINATION share/paintedwall/gamescope-protocols)
install(FILES "${root}/source/LICENSE" DESTINATION share/licenses/gamescope-protocols)
install(FILES "${root}/PaintedWallGamescopeProtocolsConfig.cmake"
    DESTINATION lib/cmake/PaintedWallGamescopeProtocols)
