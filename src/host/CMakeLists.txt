# The sums behind the power limits, which the shell's power rows use on every system.
add_library(opensu_power_limits STATIC power_governor.cpp)
add_library(opensu::power_limits ALIAS opensu_power_limits)
target_include_directories(opensu_power_limits PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_compile_features(opensu_power_limits PUBLIC cxx_std_20)
opensu_warnings(opensu_power_limits)
# What is the same of any system's `Screens`: which is next, a machine's own one and a mode's name.
add_library(opensu_next_screen STATIC next_screen.cpp screen_mode.cpp)
add_library(opensu::next_screen ALIAS opensu_next_screen)
target_include_directories(opensu_next_screen PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(opensu_next_screen PUBLIC opensu::command)
target_compile_features(opensu_next_screen PUBLIC cxx_std_20)
opensu_warnings(opensu_next_screen)
# What programs ask the player for, where openSU can be asked: Wine's requests on a Unix socket, and
# the one queue all of them wait in.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR ANDROID)
    add_library(opensu_file_requests STATIC file_names.cpp joined_file_requests.cpp wine_file_requests.cpp)
    add_library(opensu::file_requests ALIAS opensu_file_requests)
    target_include_directories(opensu_file_requests PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" INTERFACE "${CMAKE_SOURCE_DIR}/src")
    target_link_libraries(opensu_file_requests PUBLIC opensu::launch PRIVATE opensu::net lucent::lucent)
    target_compile_features(opensu_file_requests PUBLIC cxx_std_20)
    opensu_warnings(opensu_file_requests)
endif()
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

# Host services behind seams: Bluetooth (BlueZ), power (logind) and the backlight. Each is an
# interface plus a real backend that runs the system's own tools through a `Runner`. openSU's
# polkit agent serves an object on the system bus and its file requests one on the session bus, which
# needs sd-bus.
add_library(opensu_host STATIC runner.cpp bluetooth.cpp bluetooth_pairing.cpp desktop_request.cpp login_session_end.cpp power.cpp
            root_install.cpp session_mode.cpp root_helper.cpp backlight.cpp desktop_night_light.cpp polkit_helper.cpp
            polkit_authentication.cpp polkit_agent.cpp file_requests.cpp file_chooser_object.cpp mime_types.cpp sd_bus.cpp wifi_networks.cpp input_plumber.cpp power_profiles.cpp
            screens.cpp drm_modes.cpp sysfs_file.cpp performance_sensors.cpp logind_block.cpp desktop_activity.cpp desktop_notices.cpp idle_sleep.cpp)
add_library(opensu::host ALIAS opensu_host)
target_link_libraries(opensu_host PUBLIC opensu::next_screen PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(opensu_host PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" INTERFACE "${CMAKE_SOURCE_DIR}/src")
pkg_check_modules(LIBSYSTEMD IMPORTED_TARGET libsystemd)
if(NOT LIBSYSTEMD_FOUND)
    opensu_missing_package("openSU's polkit agent needs sd-bus from libsystemd"
        FEDORA systemd-devel DEBIAN libsystemd-dev ARCH systemd-libs)
endif()
target_link_libraries(opensu_host PUBLIC opensu::command opensu::file_requests opensu::next_screen opensu::power_limits
                      PRIVATE opensu::fileio opensu::launch opensu::net opensu::secrets lucent::lucent
                              PkgConfig::LIBSYSTEMD)
target_compile_features(opensu_host PUBLIC cxx_std_20)
opensu_warnings(opensu_host)


# The root-run scripts, built in so the root steps are staged from the binary itself.
set(opensu_session_scripts "${CMAKE_SOURCE_DIR}/packaging/root-install.sh"
    "${CMAKE_SOURCE_DIR}/packaging/install-session.sh"
    "${CMAKE_SOURCE_DIR}/packaging/opensu-session-select.sh"
    "${CMAKE_SOURCE_DIR}/packaging/install-root-helper.sh"
    "${CMAKE_SOURCE_DIR}/packaging/opensu-root-helper.sh")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${opensu_session_scripts})
file(READ "${CMAKE_SOURCE_DIR}/packaging/root-install.sh" OPENSU_ROOT_INSTALL_SH)
file(READ "${CMAKE_SOURCE_DIR}/packaging/install-session.sh" OPENSU_INSTALL_SESSION_SH)
file(READ "${CMAKE_SOURCE_DIR}/packaging/opensu-session-select.sh" OPENSU_SESSION_SELECT_SH)
file(READ "${CMAKE_SOURCE_DIR}/packaging/install-root-helper.sh" OPENSU_INSTALL_ROOT_HELPER_SH)
file(READ "${CMAKE_SOURCE_DIR}/packaging/opensu-root-helper.sh" OPENSU_ROOT_HELPER_SH)
configure_file(session_scripts.hpp.in "${CMAKE_CURRENT_BINARY_DIR}/generated/session_scripts.hpp" @ONLY)
target_include_directories(opensu_host PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
