# The runner's owners through their shipping code, fake cores, and opensu-retro end to end.
pkg_check_modules(TEST_PNG REQUIRED IMPORTED_TARGET libpng)

foreach(core fake_core fake_crashing_core fake_stateless_core fake_vulkan_core fake_late_save_core)
    add_library(${core} SHARED fake_core.cpp)
    target_link_libraries(${core} PRIVATE opensu::libretro_header)
    opensu_warnings(${core})
    set_target_properties(${core} PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden)
endforeach()
target_compile_definitions(fake_crashing_core PRIVATE FAKE_CORE_CRASH)
target_compile_definitions(fake_stateless_core PRIVATE FAKE_CORE_NO_STATE)
target_compile_definitions(fake_vulkan_core PRIVATE FAKE_CORE_VULKAN)
target_compile_definitions(fake_late_save_core PRIVATE FAKE_CORE_LATE_SAVE)
target_link_libraries(fake_vulkan_core PRIVATE opensu::vulkan)

foreach(name video_frame frame_art audio_sink joypad screen_pointer save_memory core_environment core_rumble core vulkan_messages
        netplay_link arcade_panel touch_layout control_server lrps2_card)
    add_executable(retro_${name}_test ${name}_test.cpp)
    target_link_libraries(retro_${name}_test PRIVATE opensu::retro)
    target_include_directories(retro_${name}_test
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../ui" "${CMAKE_CURRENT_SOURCE_DIR}/../support")
    target_compile_definitions(retro_${name}_test
        PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
    opensu_warnings(retro_${name}_test)
endforeach()
foreach(name video_frame frame_art audio_sink joypad screen_pointer save_memory core_environment core_rumble vulkan_messages
        netplay_link arcade_panel touch_layout control_server lrps2_card)
    add_test(NAME retro_${name} COMMAND retro_${name}_test)
endforeach()
add_test(NAME retro_core COMMAND retro_core_test "$<TARGET_FILE:fake_core>")

add_executable(retro_runner_test runner_test.cpp)
target_link_libraries(retro_runner_test
    PRIVATE PkgConfig::TEST_PNG lucent::lucent opensu::libretro_header opensu::command)
target_include_directories(retro_runner_test
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../ui" "${CMAKE_CURRENT_SOURCE_DIR}/../support")
target_compile_definitions(retro_runner_test
    PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(retro_runner_test)
add_dependencies(retro_runner_test opensu-retro fake_core fake_crashing_core fake_stateless_core
    fake_vulkan_core fake_late_save_core)
add_test(NAME retro_runner
    COMMAND retro_runner_test "$<TARGET_FILE:opensu-retro>" "$<TARGET_FILE:fake_core>"
            "$<TARGET_FILE:fake_crashing_core>" "$<TARGET_FILE:fake_stateless_core>"
            "$<TARGET_FILE:fake_vulkan_core>" "$<TARGET_FILE:fake_late_save_core>")
set_tests_properties(retro_runner PROPERTIES TIMEOUT 120)

add_executable(retro_achievement_test achievement_test.cpp)
target_link_libraries(retro_achievement_test PRIVATE opensu::achievements opensu::launch lucent::lucent)
target_include_directories(retro_achievement_test
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../ui" "${CMAKE_CURRENT_SOURCE_DIR}/../support")
target_compile_definitions(retro_achievement_test
    PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(retro_achievement_test)
add_dependencies(retro_achievement_test opensu-retro fake_core)
add_test(NAME retro_achievement
    COMMAND retro_achievement_test "$<TARGET_FILE:opensu-retro>" "$<TARGET_FILE:fake_core>")
