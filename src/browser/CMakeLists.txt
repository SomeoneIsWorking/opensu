# paintedwall-browser: Painted Wall's own browser, a WebKitGTK window on the stage for pages looked up
# while playing and for store sign-ins, which it finishes on the store's redirect (`--watch`).
# Linux's alone; other platforms' engines come later.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
    add_library(paintedwall_browser_options STATIC browser_options.cpp)
    target_include_directories(paintedwall_browser_options PUBLIC "${CMAKE_SOURCE_DIR}/src")
    target_compile_features(paintedwall_browser_options PUBLIC cxx_std_20)
    paintedwall_warnings(paintedwall_browser_options)

    pkg_check_modules(WEBKIT IMPORTED_TARGET webkit2gtk-4.1)
    if(NOT WEBKIT_FOUND)
        paintedwall_missing_package("Painted Wall needs WebKitGTK 4.1 for its browser"
            FEDORA webkit2gtk4.1-devel DEBIAN libwebkit2gtk-4.1-dev)
    endif()
    add_executable(paintedwall-browser main.cpp browser_window.cpp)
    target_link_libraries(paintedwall-browser PRIVATE paintedwall_browser_options PkgConfig::WEBKIT
        lucent::lucent)
    # Needs only what it calls: the AppImage takes WebKitGTK and GTK from the system.
    target_link_options(paintedwall-browser PRIVATE "LINKER:--as-needed")
    paintedwall_warnings(paintedwall-browser)
    # Beside paintedwall, in the build tree as installed, where the shell looks for it.
    set_target_properties(paintedwall-browser PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src")
    install(TARGETS paintedwall-browser RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
