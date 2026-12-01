# Run by `cmake --install`: the application menu entry, whose Exec is the installed paintedwall under the
# prefix this install goes to (`--prefix` included), or PAINTEDWALL_DESKTOP_EXEC when the build set one.
# Set by the install(CODE) before it: paintedwall_desktop_template, paintedwall_desktop_exec (may be empty),
# paintedwall_desktop_bindir, paintedwall_desktop_datadir, paintedwall_desktop_stage.
if(paintedwall_desktop_exec)
    set(PAINTEDWALL_DESKTOP_EXEC "${paintedwall_desktop_exec}")
else()
    cmake_path(ABSOLUTE_PATH paintedwall_desktop_bindir BASE_DIRECTORY "${CMAKE_INSTALL_PREFIX}"
        NORMALIZE OUTPUT_VARIABLE bindir)
    set(PAINTEDWALL_DESKTOP_EXEC "${bindir}/paintedwall")
endif()
file(READ "${paintedwall_desktop_template}" template)
string(CONFIGURE "${template}" entry @ONLY)
file(WRITE "${paintedwall_desktop_stage}/paintedwall.desktop" "${entry}")
file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/${paintedwall_desktop_datadir}/applications"
    TYPE FILE FILES "${paintedwall_desktop_stage}/paintedwall.desktop")
