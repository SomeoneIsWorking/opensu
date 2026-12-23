# A program with windows of its own: on Windows it runs without a console window, and main() stays
# its entry point. Its manifest makes UTF-8 its code page, so a path through a narrow string opens in
# a user folder with any letter (Windows 10 1903 and later).
function(opensu_windowed target)
    if(WIN32)
        set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE TRUE)
        target_link_options(${target} PRIVATE /ENTRY:mainCRTStartup)
        target_sources(${target} PRIVATE "${CMAKE_SOURCE_DIR}/packaging/windows/utf8.manifest")
    endif()
endfunction()
