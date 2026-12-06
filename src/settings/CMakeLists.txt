# The setting layers, the schema declaring what they hold, and the video, frame generation and
# scaling settings: no shell dependencies, so paintedwall-retro reads the per-launch file with the same owner
# the shell writes it with.
add_library(paintedwall_setting_layers STATIC setting_layers.cpp setting_choices.cpp setting_schema.cpp
    setting_scope.cpp video_settings.cpp rumble_settings.cpp framegen_settings.cpp scaling_settings.cpp
    core_option_settings.cpp)
add_library(paintedwall::setting_layers ALIAS paintedwall_setting_layers)
target_link_libraries(paintedwall_setting_layers PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(paintedwall_setting_layers PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_setting_layers PRIVATE lucent::lucent)
target_compile_features(paintedwall_setting_layers PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_setting_layers)

add_library(paintedwall_settings STATIC settings.cpp install_folders.cpp integrations.cpp mapping_store.cpp
    game_settings_store.cpp emulator_pick_migration.cpp night_light_choice.cpp sound_set.cpp
    save_share_kind.cpp)
add_library(paintedwall::settings ALIAS paintedwall_settings)
target_link_libraries(paintedwall_settings PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(paintedwall_settings PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_settings PUBLIC paintedwall::library paintedwall::input paintedwall::setting_layers
    PRIVATE paintedwall::fileio lucent::lucent)
target_compile_features(paintedwall_settings PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_settings)
