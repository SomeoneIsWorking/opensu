# The setting layers, their file (game-settings.json), the schema declaring what they hold, and the
# video, frame generation, scaling and vibration settings: no shell dependencies, so opensu-retro reads
# the per-launch file and opensu-pads the vibration strength with the same owner the shell writes them
# with.
add_library(opensu_setting_layers STATIC setting_layers.cpp setting_choices.cpp setting_schema.cpp
    setting_scope.cpp video_settings.cpp rumble_settings.cpp pad_shown_setting.cpp sound_settings.cpp framegen_settings.cpp scaling_settings.cpp
    core_option_settings.cpp shader_parameters.cpp shader_parameter_settings.cpp game_settings_store.cpp)
add_library(opensu::setting_layers ALIAS opensu_setting_layers)
target_link_libraries(opensu_setting_layers PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(opensu_setting_layers PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(opensu_setting_layers PRIVATE opensu::fileio lucent::lucent)
target_compile_features(opensu_setting_layers PUBLIC cxx_std_20)
opensu_warnings(opensu_setting_layers)

# The on-screen keyboard's choices alone, which opensu-input-method reads and keeps.
add_library(opensu_keyboard_setting STATIC keyboard_setting.cpp)
add_library(opensu::keyboard_setting ALIAS opensu_keyboard_setting)
target_include_directories(opensu_keyboard_setting PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(opensu_keyboard_setting PUBLIC opensu::input nlohmann_json::nlohmann_json
    PRIVATE opensu::fileio lucent::lucent)
target_compile_features(opensu_keyboard_setting PUBLIC cxx_std_20)
opensu_warnings(opensu_keyboard_setting)

# The pads' calibrations alone, which opensu-pads reads.
add_library(opensu_pad_calibration_setting STATIC pad_calibration_setting.cpp)
add_library(opensu::pad_calibration_setting ALIAS opensu_pad_calibration_setting)
target_include_directories(opensu_pad_calibration_setting PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(opensu_pad_calibration_setting PUBLIC opensu::pad nlohmann_json::nlohmann_json
    PRIVATE lucent::lucent)
target_compile_features(opensu_pad_calibration_setting PUBLIC cxx_std_20)
opensu_warnings(opensu_pad_calibration_setting)

# The interface sound sets alone, which the interface themes name.
add_library(opensu_sound_set STATIC sound_set.cpp)
add_library(opensu::sound_set ALIAS opensu_sound_set)
target_include_directories(opensu_sound_set PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(opensu_sound_set PUBLIC cxx_std_20)
opensu_warnings(opensu_sound_set)
opensu_shell_part()

add_library(opensu_settings STATIC settings.cpp install_folders.cpp integrations.cpp mapping_store.cpp
    emulator_pick_migration.cpp night_light_choice.cpp message_notices_choice.cpp save_share_kind.cpp)
add_library(opensu::settings ALIAS opensu_settings)
target_link_libraries(opensu_settings PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(opensu_settings PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(opensu_settings PUBLIC opensu::library opensu::input opensu::setting_layers
    opensu::keyboard_setting opensu::pad_calibration_setting opensu::sound_set
    PRIVATE opensu::fileio lucent::lucent)
target_compile_features(opensu_settings PUBLIC cxx_std_20)
opensu_warnings(opensu_settings)
