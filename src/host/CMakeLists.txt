# Host services behind seams: Bluetooth (BlueZ), power (logind) and the backlight. Each is an
# interface plus a real backend that runs the system's own tools through a `Runner`. Painted Wall's
# polkit agent serves an object on the system bus, which needs sd-bus.
add_library(paintedwall_host STATIC runner.cpp bluetooth.cpp desktop_request.cpp login_session_end.cpp power.cpp
            root_install.cpp session_mode.cpp root_helper.cpp backlight.cpp desktop_night_light.cpp polkit_helper.cpp
            polkit_authentication.cpp polkit_agent.cpp sd_bus.cpp input_plumber.cpp power_profiles.cpp
            screens.cpp sysfs_file.cpp performance_sensors.cpp)
add_library(paintedwall::host ALIAS paintedwall_host)
target_link_libraries(paintedwall_host PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(paintedwall_host PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" INTERFACE "${CMAKE_SOURCE_DIR}/src")
pkg_check_modules(LIBSYSTEMD IMPORTED_TARGET libsystemd)
if(NOT LIBSYSTEMD_FOUND)
    paintedwall_missing_package("Painted Wall's polkit agent needs sd-bus from libsystemd"
        FEDORA systemd-devel DEBIAN libsystemd-dev ARCH systemd-libs)
endif()
target_link_libraries(paintedwall_host PUBLIC paintedwall::command
                      PRIVATE paintedwall::fileio paintedwall::launch paintedwall::secrets lucent::lucent
                              PkgConfig::LIBSYSTEMD)
target_compile_features(paintedwall_host PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_host)


# The root-run scripts, built in so the root steps are staged from the binary itself.
set(paintedwall_session_scripts "${CMAKE_SOURCE_DIR}/packaging/root-install.sh"
    "${CMAKE_SOURCE_DIR}/packaging/install-session.sh"
    "${CMAKE_SOURCE_DIR}/packaging/paintedwall-session-select.sh"
    "${CMAKE_SOURCE_DIR}/packaging/install-root-helper.sh"
    "${CMAKE_SOURCE_DIR}/packaging/paintedwall-root-helper.sh")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${paintedwall_session_scripts})
file(READ "${CMAKE_SOURCE_DIR}/packaging/root-install.sh" PAINTEDWALL_ROOT_INSTALL_SH)
file(READ "${CMAKE_SOURCE_DIR}/packaging/install-session.sh" PAINTEDWALL_INSTALL_SESSION_SH)
file(READ "${CMAKE_SOURCE_DIR}/packaging/paintedwall-session-select.sh" PAINTEDWALL_SESSION_SELECT_SH)
file(READ "${CMAKE_SOURCE_DIR}/packaging/install-root-helper.sh" PAINTEDWALL_INSTALL_ROOT_HELPER_SH)
file(READ "${CMAKE_SOURCE_DIR}/packaging/paintedwall-root-helper.sh" PAINTEDWALL_ROOT_HELPER_SH)
configure_file(session_scripts.hpp.in "${CMAKE_CURRENT_BINARY_DIR}/generated/session_scripts.hpp" @ONLY)
target_include_directories(paintedwall_host PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
