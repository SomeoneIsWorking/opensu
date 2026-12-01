# Writes the build version header at build time, so About names the commit the build was made
# from. Run with -DSOURCE_DIR, -DINPUT, -DOUTPUT and, for a release, -DPAINTEDWALL_VERSION.
if(NOT PAINTEDWALL_VERSION)
    execute_process(
        COMMAND git -C "${SOURCE_DIR}" describe --tags --always --dirty
        OUTPUT_VARIABLE PAINTEDWALL_VERSION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    string(REGEX REPLACE "^v" "" PAINTEDWALL_VERSION "${PAINTEDWALL_VERSION}")
endif()
# configure_file leaves the header untouched when the version did not change.
configure_file("${INPUT}" "${OUTPUT}" @ONLY)
