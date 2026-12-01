# The xdg-dbus-proxy fork Isolated Steam's filtered desktop bus runs (`steam::SecretBus`). Stock
# xdg-dbus-proxy lets a filtered client signal only names its policy names, so Steam Runtime's
# launcher service cannot answer Steam's launch client; the fork's --peers-talk lets the clients
# of one proxy talk to each other. Built in the shared third-party prefix (cmake/thirdparty) and
# found as `find_package(PaintedWallDBusProxy)`; a tree only copies the binary, staged and installed at
# <libexecdir>/paintedwall/xdg-dbus-proxy as Gamescope is.

include(GNUInstallDirs)
include(ThirdParty)

option(PAINTEDWALL_BUILD_DBUS_PROXY
    "Stage the pinned xdg-dbus-proxy fork. OFF only for development of the rest of paintedwall: \
Isolated Steam then refuses to start" ON)

set(PAINTEDWALL_DBUS_PROXY_RELATIVE "${CMAKE_INSTALL_LIBEXECDIR}/paintedwall/xdg-dbus-proxy")

function(paintedwall_add_dbus_proxy)
    paintedwall_require_thirdparty(PaintedWallDBusProxy "${PAINTEDWALL_DBUS_PROXY_COMMIT}" PAINTEDWALL_BUILD_DBUS_PROXY)
    set(staged "${CMAKE_BINARY_DIR}/${PAINTEDWALL_DBUS_PROXY_RELATIVE}")
    add_custom_command(OUTPUT "${staged}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PaintedWallDBusProxy_EXECUTABLE}" "${staged}"
        DEPENDS "${PaintedWallDBusProxy_EXECUTABLE}"
        COMMENT "Staging xdg-dbus-proxy"
        VERBATIM)
    add_custom_target(paintedwall_dbus_proxy DEPENDS "${staged}")
    install(PROGRAMS "${staged}" DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}/paintedwall")
endfunction()
