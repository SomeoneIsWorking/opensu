# opensu-pads: openSU's pad service, which serves every program calibrated virtual pads of the
# controllers, for opensu-os. Linux's alone.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
    pkg_check_modules(LIBSYSTEMD IMPORTED_TARGET libsystemd)
    if(NOT LIBSYSTEMD_FOUND)
        opensu_missing_package("opensu-pads follows the seat's user through sd-login from libsystemd"
            FEDORA systemd-devel DEBIAN libsystemd-dev ARCH systemd-libs)
    endif()
    add_executable(opensu-pads main.cpp pad_service.cpp seat_user.cpp)
    target_include_directories(opensu-pads PRIVATE "${CMAKE_SOURCE_DIR}/src")
    target_link_libraries(opensu-pads PRIVATE opensu::pad opensu::config opensu::setting_layers
        opensu::pad_calibration_setting lucent::lucent PkgConfig::LIBSYSTEMD)
    opensu_warnings(opensu-pads)
    set_target_properties(opensu-pads PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src")
    # Only opensu-os runs it, as a system service that keeps the pads it serves from the seat.
    if(OPENSU_PRODUCT STREQUAL "os")
        install(TARGETS opensu-pads RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
        install(FILES "${CMAKE_SOURCE_DIR}/packaging/systemd/opensu-pads.service"
            DESTINATION lib/systemd/system)
        install(FILES "${CMAKE_SOURCE_DIR}/packaging/udev/72-opensu-pads.rules"
            DESTINATION lib/udev/rules.d)
    endif()
endif()
