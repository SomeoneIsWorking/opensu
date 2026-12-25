add_executable(bluetooth_test bluetooth_test.cpp)
target_link_libraries(bluetooth_test PRIVATE opensu::host)
opensu_warnings(bluetooth_test)
add_test(NAME bluetooth COMMAND bluetooth_test)

add_executable(power_test power_test.cpp)
target_link_libraries(power_test PRIVATE opensu::host)
opensu_warnings(power_test)
add_test(NAME power COMMAND power_test)

add_executable(backlight_test backlight_test.cpp)
target_link_libraries(backlight_test PRIVATE opensu::host)
opensu_warnings(backlight_test)
target_compile_definitions(backlight_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME backlight COMMAND backlight_test)

add_executable(desktop_request_test desktop_request_test.cpp)
target_link_libraries(desktop_request_test PRIVATE opensu::host)
opensu_warnings(desktop_request_test)
target_compile_definitions(desktop_request_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME desktop_request COMMAND desktop_request_test)

add_executable(session_mode_test session_mode_test.cpp)
target_link_libraries(session_mode_test PRIVATE opensu::host)
opensu_warnings(session_mode_test)
target_compile_definitions(session_mode_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME session_mode COMMAND session_mode_test)

# The root-run scripts, against a temp root; a root caller would ignore the root, so it is skipped.
add_executable(session_scripts_test session_scripts_test.cpp)
target_link_libraries(session_scripts_test PRIVATE opensu::host)
opensu_warnings(session_scripts_test)
target_compile_definitions(session_scripts_test PRIVATE
    OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch"
    OPENSU_PACKAGING_DIR="${CMAKE_SOURCE_DIR}/packaging")
add_test(NAME session_scripts COMMAND session_scripts_test)
set_tests_properties(session_scripts PROPERTIES SKIP_RETURN_CODE 77)

add_executable(login_session_end_test login_session_end_test.cpp)
target_link_libraries(login_session_end_test PRIVATE opensu::host)
opensu_warnings(login_session_end_test)
target_compile_definitions(login_session_end_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME login_session_end COMMAND login_session_end_test)

add_executable(desktop_night_light_test desktop_night_light_test.cpp)
target_link_libraries(desktop_night_light_test PRIVATE opensu::host)
opensu_warnings(desktop_night_light_test)
target_compile_definitions(desktop_night_light_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME desktop_night_light COMMAND desktop_night_light_test)

add_executable(polkit_test polkit_test.cpp)
target_link_libraries(polkit_test PRIVATE opensu::host opensu::launch)
opensu_warnings(polkit_test)
target_compile_definitions(polkit_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME polkit COMMAND polkit_test)

add_executable(input_plumber_test input_plumber_test.cpp)
target_link_libraries(input_plumber_test PRIVATE opensu::host)
opensu_warnings(input_plumber_test)
add_test(NAME input_plumber COMMAND input_plumber_test)

add_executable(power_governor_test power_governor_test.cpp)
target_link_libraries(power_governor_test PRIVATE opensu::host)
opensu_warnings(power_governor_test)
add_test(NAME power_governor COMMAND power_governor_test)

add_executable(power_profiles_test power_profiles_test.cpp)
target_link_libraries(power_profiles_test PRIVATE opensu::host)
opensu_warnings(power_profiles_test)
target_compile_definitions(power_profiles_test PRIVATE
    OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME power_profiles COMMAND power_profiles_test)

add_executable(root_helper_scripts_test root_helper_scripts_test.cpp)
target_link_libraries(root_helper_scripts_test PRIVATE opensu::host)
opensu_warnings(root_helper_scripts_test)
target_compile_definitions(root_helper_scripts_test PRIVATE
    OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch"
    OPENSU_PACKAGING_DIR="${CMAKE_SOURCE_DIR}/packaging")
add_test(NAME root_helper_scripts COMMAND root_helper_scripts_test)
set_tests_properties(root_helper_scripts PROPERTIES SKIP_RETURN_CODE 77)

add_executable(screens_test screens_test.cpp)
target_link_libraries(screens_test PRIVATE opensu::host)
target_compile_definitions(screens_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(screens_test)
add_test(NAME screens COMMAND screens_test)

add_executable(performance_sensors_test performance_sensors_test.cpp)
target_link_libraries(performance_sensors_test PRIVATE opensu::host)
opensu_warnings(performance_sensors_test)
target_compile_definitions(performance_sensors_test PRIVATE
    OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME performance_sensors COMMAND performance_sensors_test)

add_executable(desktop_activity_test desktop_activity_test.cpp)
target_link_libraries(desktop_activity_test PRIVATE opensu::host)
opensu_warnings(desktop_activity_test)
add_test(NAME desktop_activity COMMAND desktop_activity_test)

add_executable(wifi_networks_test wifi_networks_test.cpp)
target_link_libraries(wifi_networks_test PRIVATE opensu::host)
opensu_warnings(wifi_networks_test)
add_test(NAME wifi_networks COMMAND wifi_networks_test)

add_executable(idle_sleep_test idle_sleep_test.cpp)
target_link_libraries(idle_sleep_test PRIVATE opensu::host)
opensu_warnings(idle_sleep_test)
add_test(NAME idle_sleep COMMAND idle_sleep_test)

# The test is the portal's end of the connection, which sd-bus speaks.
pkg_check_modules(LIBSYSTEMD REQUIRED IMPORTED_TARGET libsystemd)
add_executable(file_chooser_object_test file_chooser_object_test.cpp)
target_link_libraries(file_chooser_object_test PRIVATE opensu::host opensu::launch PkgConfig::LIBSYSTEMD)
opensu_warnings(file_chooser_object_test)
target_compile_definitions(file_chooser_object_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME file_chooser_object COMMAND file_chooser_object_test)

add_executable(wine_file_requests_test wine_file_requests_test.cpp)
target_link_libraries(wine_file_requests_test PRIVATE opensu::host)
opensu_warnings(wine_file_requests_test)
target_compile_definitions(wine_file_requests_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME wine_file_requests COMMAND wine_file_requests_test)
