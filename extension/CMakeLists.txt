# The sign-in extension as one .xpi: a sandboxed browser's file picker hands over only the file
# chosen, so a bare manifest.json loads without its scripts.
set(PAINTEDWALL_SIGNIN_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/paintedwall-signin/manifest.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/paintedwall-signin/background.js")
set(PAINTEDWALL_SIGNIN_XPI "${CMAKE_CURRENT_BINARY_DIR}/paintedwall-signin.xpi")

add_custom_command(
    OUTPUT "${PAINTEDWALL_SIGNIN_XPI}"
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${PAINTEDWALL_SIGNIN_XPI}" --format=zip manifest.json
            background.js
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/paintedwall-signin"
    DEPENDS ${PAINTEDWALL_SIGNIN_SOURCES}
    COMMENT "Packing the sign-in extension")
add_custom_target(paintedwall_signin_xpi ALL DEPENDS "${PAINTEDWALL_SIGNIN_XPI}")

install(FILES "${PAINTEDWALL_SIGNIN_XPI}" DESTINATION "${CMAKE_INSTALL_DATADIR}/paintedwall")
