add_executable(effect_test effect_test.cpp)
target_link_libraries(effect_test PRIVATE opensu::audio_model)
opensu_warnings(effect_test)
add_test(NAME effect COMMAND effect_test)

add_executable(volume_test volume_test.cpp)
target_link_libraries(volume_test PRIVATE opensu::audio_model)
opensu_warnings(volume_test)
add_test(NAME volume COMMAND volume_test)

pkg_check_modules(TEST_VORBISENC REQUIRED IMPORTED_TARGET vorbisenc vorbis ogg)
add_executable(sdl_sound_player_test sdl_sound_player_test.cpp)
target_link_libraries(sdl_sound_player_test
    PRIVATE opensu::audio opensu::command PkgConfig::TEST_VORBISENC lucent::lucent)
target_compile_definitions(sdl_sound_player_test
    PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(sdl_sound_player_test)
add_test(NAME sdl_sound_player COMMAND sdl_sound_player_test)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND OPENSU_BUILD_SDL_FORK)
    add_executable(saved_mute_test saved_mute_test.cpp)
    target_link_libraries(saved_mute_test
        PRIVATE opensu::audio opensu::command nlohmann_json::nlohmann_json lucent::lucent)
    target_compile_definitions(saved_mute_test
        PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
    opensu_warnings(saved_mute_test)
    add_test(NAME saved_mute COMMAND saved_mute_test)
    set_tests_properties(saved_mute PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    add_executable(sink_return_test sink_return_test.cpp)
    target_link_libraries(sink_return_test
        PRIVATE opensu::audio opensu::command nlohmann_json::nlohmann_json lucent::lucent)
    target_compile_definitions(sink_return_test
        PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
    opensu_warnings(sink_return_test)
    add_test(NAME sink_return COMMAND sink_return_test)
    set_tests_properties(sink_return PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
endif()

add_executable(shipped_sounds_test shipped_sounds_test.cpp)
target_link_libraries(shipped_sounds_test PRIVATE opensu::audio opensu::settings lucent::lucent)
target_compile_definitions(shipped_sounds_test PRIVATE OPENSU_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets")
opensu_warnings(shipped_sounds_test)
add_test(NAME shipped_sounds COMMAND shipped_sounds_test)

add_executable(live_pacing_test live_pacing_test.cpp)
target_link_libraries(live_pacing_test PRIVATE opensu::audio_model)
opensu_warnings(live_pacing_test)
add_test(NAME live_pacing COMMAND live_pacing_test)

add_executable(screen_sink_test screen_sink_test.cpp)
target_link_libraries(screen_sink_test PRIVATE opensu::audio_model)
opensu_warnings(screen_sink_test)
add_test(NAME screen_sink COMMAND screen_sink_test)
