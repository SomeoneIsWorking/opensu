# opensu-browser: openSU's own browser, a WebKitGTK window on the stage for pages looked up
# while playing and for store sign-ins, which it finishes on the store's redirect (`--watch`).
# Linux's alone; other platforms' engines come later.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
    add_library(opensu_browser_options STATIC browser_options.cpp)
    target_include_directories(opensu_browser_options PUBLIC "${CMAKE_SOURCE_DIR}/src")
    target_compile_features(opensu_browser_options PUBLIC cxx_std_20)
    opensu_warnings(opensu_browser_options)

    pkg_check_modules(WEBKIT IMPORTED_TARGET webkit2gtk-4.1)
    if(NOT WEBKIT_FOUND)
        opensu_missing_package("openSU needs WebKitGTK 4.1 for its browser"
            FEDORA webkit2gtk4.1-devel DEBIAN libwebkit2gtk-4.1-dev)
    endif()
    add_executable(opensu-browser main.cpp browser_window.cpp)
    target_link_libraries(opensu-browser PRIVATE opensu_browser_options PkgConfig::WEBKIT
        lucent::lucent)
    # Needs only what it calls: the AppImage takes WebKitGTK and GTK from the system.
    target_link_options(opensu-browser PRIVATE "LINKER:--as-needed")
    opensu_warnings(opensu-browser)
    # Beside opensu, in the build tree as installed, where the shell looks for it.
    set_target_properties(opensu-browser PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src")
    install(TARGETS opensu-browser RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
