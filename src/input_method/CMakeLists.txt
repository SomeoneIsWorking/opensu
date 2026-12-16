# opensu-input-method: openSU's on-screen keyboard as a Wayland compositor's input method
# (input-method-unstable-v1, which KWin offers), for opensu-os. Linux's alone.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
    pkg_check_modules(XKBCOMMON IMPORTED_TARGET xkbcommon)
    opensu_add_wayland_client(opensu_input_method_protocols
        "${OPENSU_WAYLAND_PROTOCOLS_DIR}/unstable/input-method/input-method-unstable-v1.xml"
        "${OPENSU_WAYLAND_PROTOCOLS_DIR}/unstable/xdg-output/xdg-output-unstable-v1.xml")
    add_executable(opensu-input-method main.cpp input_method_link.cpp keyboard_panel.cpp)
    target_include_directories(opensu-input-method PRIVATE "${CMAKE_SOURCE_DIR}/src")
    target_link_libraries(opensu-input-method PRIVATE opensu::keyboard opensu::pad opensu::display
        opensu::config opensu::keyboard_setting opensu::theme opensu_input_method_protocols PkgConfig::XKBCOMMON
        PkgConfig::SDL3 lucent::lucent)
    opensu_warnings(opensu-input-method)
    set_target_properties(opensu-input-method PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src")
    # Only opensu-os runs it; the shell builds it for coverage.
    if(OPENSU_PRODUCT STREQUAL "os")
        install(TARGETS opensu-input-method RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    endif()
endif()
