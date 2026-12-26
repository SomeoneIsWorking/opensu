add_executable(config_test config_test.cpp)
target_link_libraries(config_test PRIVATE opensu::config opensu::clock)
add_test(NAME config_session_default COMMAND config_test default)
add_test(NAME config_session_inherited COMMAND config_test inherited)
set_tests_properties(config_session_default PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_SESSION=unset:")
set_tests_properties(config_session_inherited PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_SESSION=set:opensu-test-named")

foreach(mode default standard pages invalid)
    add_test(NAME config_home_${mode} COMMAND config_test home-${mode})
endforeach()
set_tests_properties(config_home_default PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_HOME_MODE=unset:")
set_tests_properties(config_home_standard PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_HOME_MODE=set:standard")
set_tests_properties(config_home_pages PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_HOME_MODE=set:pages")
set_tests_properties(config_home_invalid PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_HOME_MODE=set:paged")

add_test(NAME config_time_format COMMAND config_test time-format)

add_test(NAME config_gamescope COMMAND config_test gamescope)

add_test(NAME config_display_scale COMMAND config_test display-scale)
add_test(NAME config_display_scale_default COMMAND config_test display-scale-default)
add_test(NAME config_display_scale_invalid COMMAND config_test display-scale-default)
set_tests_properties(config_display_scale PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_DISPLAY_SCALE=set:2.625")
set_tests_properties(config_display_scale_default PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_DISPLAY_SCALE=unset:")
set_tests_properties(config_display_scale_invalid PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_DISPLAY_SCALE=set:0")

add_test(NAME config_television COMMAND config_test television)
set_tests_properties(config_television PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_TELEVISION=set:1")

add_test(NAME config_battery_stand_in COMMAND config_test battery-stand-in)
set_tests_properties(config_battery_stand_in PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_BATTERY=set:37,charging")
add_test(NAME config_wifi_stand_in COMMAND config_test wifi-stand-in)
set_tests_properties(config_wifi_stand_in PROPERTIES
    ENVIRONMENT_MODIFICATION "OPENSU_WIFI=set:62")

# The user directories: XDG's on Linux, the Library and $TMPDIR on macOS.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME config_data_dir COMMAND config_test data-dir)
    add_test(NAME config_data_dir_default COMMAND config_test data-dir-default)
    set_tests_properties(config_data_dir PROPERTIES
        ENVIRONMENT_MODIFICATION "XDG_DATA_HOME=set:/xdg-data")
    set_tests_properties(config_data_dir_default PROPERTIES
        ENVIRONMENT_MODIFICATION "XDG_DATA_HOME=unset:")

    add_test(NAME config_config_dir COMMAND config_test config-dir)
    add_test(NAME config_config_dir_default COMMAND config_test config-dir-default)
    set_tests_properties(config_config_dir PROPERTIES
        ENVIRONMENT_MODIFICATION "XDG_CONFIG_HOME=set:/xdg-config")
    set_tests_properties(config_config_dir_default PROPERTIES
        ENVIRONMENT_MODIFICATION "XDG_CONFIG_HOME=unset:")

    add_test(NAME config_runtime COMMAND config_test runtime)
    add_test(NAME config_runtime_default COMMAND config_test runtime-default)
    set_tests_properties(config_runtime PROPERTIES
        ENVIRONMENT_MODIFICATION
        "XDG_RUNTIME_DIR=set:/xdg-runtime;OPENSU_RETRO_CONTROL=set:/xdg-runtime/opensu/retro-1.json")
    set_tests_properties(config_runtime_default PROPERTIES
        ENVIRONMENT_MODIFICATION "XDG_RUNTIME_DIR=unset:;OPENSU_RETRO_CONTROL=unset:")

    add_test(NAME config_state_dir COMMAND config_test state-dir)
    set_tests_properties(config_state_dir PROPERTIES
        ENVIRONMENT_MODIFICATION "XDG_STATE_HOME=set:/xdg-state")
elseif(APPLE)
    add_test(NAME config_library_dirs COMMAND config_test library-dirs)
    set_tests_properties(config_library_dirs PROPERTIES
        ENVIRONMENT_MODIFICATION "TMPDIR=set:/mac-tmp;OPENSU_RETRO_CONTROL=unset:")
endif()

add_test(NAME config_paths COMMAND config_test paths)
set_tests_properties(config_paths PROPERTIES
    ENVIRONMENT_MODIFICATION
    "OPENSU_ROM_ROOTS=set:/roms/a::/roms/b:;PATH=set:/bin-a:/bin-b")

add_executable(arguments_test arguments_test.cpp)
target_link_libraries(arguments_test PRIVATE opensu::config)
add_test(NAME config_arguments COMMAND arguments_test)

add_executable(locations_adopt_test locations_adopt_test.cpp)
target_link_libraries(locations_adopt_test PRIVATE opensu::config)
target_include_directories(locations_adopt_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../ui")
target_compile_definitions(locations_adopt_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(locations_adopt_test)
add_test(NAME locations_adopt COMMAND locations_adopt_test)
