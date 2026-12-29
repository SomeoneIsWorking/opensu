# A program with windows of its own: on Windows it runs without a console window, and main() stays
# its entry point.
function(opensu_windowed target)
    if(WIN32)
        set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE TRUE)
        target_link_options(${target} PRIVATE /ENTRY:mainCRTStartup)
    endif()
    opensu_utf8_paths(${target})
endfunction()

# On Windows a manifest makes UTF-8 the program's code page, so a path through a narrow string, an
# argument or a variable opens in a user folder with any letter (Windows 10 1903 and later).
function(opensu_utf8_paths target)
    if(WIN32)
        target_sources(${target} PRIVATE "${CMAKE_SOURCE_DIR}/packaging/windows/utf8.manifest")
    endif()
endfunction()
