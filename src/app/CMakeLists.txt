add_library(paintedwall_app STATIC shell_app.cpp shell_probes.cpp frame_timing.cpp game_backdrop.cpp wine_runners.cpp plugin_service.cpp plugin_settings.cpp emulator_downloads.cpp emulator_settings.cpp steam_library_settings.cpp rom_folder_settings.cpp artwork_delivery.cpp path_editor.cpp folder_chooser_screen.cpp settings_controller.cpp settings_screen.cpp shelf_options.cpp preferences.cpp player_files.cpp panel_flow.cpp play_wait.cpp search_controller.cpp search_screen.cpp context_menu_controller.cpp context_menu_screen.cpp shell_frame.cpp shell_window.cpp shell_tray.cpp sdl_log.cpp sdl_keys.cpp details_controller.cpp game_versions.cpp details_screen.cpp save_copy_controller.cpp save_copy_screen.cpp shared_saves.cpp save_sharing.cpp save_settings.cpp breadcrumb_trail.cpp home_screen.cpp control_channel.cpp install_job.cpp steam_install_job.cpp cli_install_job.cpp epic_install_job.cpp fumarole_install_job.cpp gog_install_job.cpp installs.cpp uninstall_job.cpp uninstall_prompt.cpp steam_update_job.cpp update_request.cpp launcher_status.cpp sign_in.cpp volume_control.cpp shortcut_editor.cpp shortcut_router.cpp shortcut_settings.cpp wine_settings.cpp chord_capture.cpp mapping_choices.cpp mapping_editor.cpp pad_owner.cpp pointing_pads.cpp wii_remote_settings.cpp pad_calibration_flow.cpp pad_check_screen.cpp ring_light_settings.cpp focus_follow.cpp edge_touch.cpp control_bridge.cpp brightness_control.cpp audio_outputs.cpp bluetooth_session.cpp controller_roster.cpp devices_controller.cpp devices_screen.cpp retro_session.cpp runner_relay.cpp retro_launch.cpp game_settings.cpp layered_settings.cpp layered_editor.cpp setting_sheet.cpp core_option_store.cpp game_presentation.cpp layer_settings.cpp night_light.cpp shader_preset_tree.cpp game_end.cpp guide_menu_controller.cpp guide_menu_screen.cpp system_controls.cpp quick_layout.cpp quick_settings_panel.cpp quick_setting_picker.cpp game_screen.cpp top_bar_clock.cpp keyboard_pad.cpp root_install_controller.cpp session_mode_words.cpp root_helper_words.cpp polkit_prompt_controller.cpp launch_mailbox.cpp downloads_board.cpp downloads_controller.cpp downloads_screen.cpp game_launch.cpp embed_socket.cpp integrations_in_force.cpp integration_options.cpp integration_settings.cpp integration_switch.cpp lan_service.cpp lan_settings.cpp player_profiles.cpp profile_settings.cpp lan_roms.cpp copy_places.cpp lan_profiles.cpp lan_login_asks.cpp peer_question.cpp lan_netplay.cpp netplay_run.cpp online_play.cpp online_screen.cpp lobby_screen.cpp remote_play.cpp remote_picture.cpp hosted_picture.cpp hosted_input.cpp game_cost.cpp together_questions.cpp passed_asks.cpp close_asks.cpp busy_host.cpp remote_input.cpp remote_touch.cpp library_additions.cpp folder_controller.cpp row_page_screen.cpp integration_wizard.cpp fumarole_sign_in.cpp fumarole_qr_screen.cpp steamgriddb_account.cpp artwork_settings.cpp interface_sounds.cpp interface_sound_settings.cpp interface_theme_settings.cpp interface_size_setting.cpp menu_music.cpp cover_picker_controller.cpp cover_picker_screen.cpp steamgriddb_covers.cpp remote_cover_offers.cpp giveaways_controller.cpp giveaways_screen.cpp offer_claim.cpp own_games_controller.cpp import_picks.cpp import_picks_screen.cpp game_match_controller.cpp game_match_screen.cpp)
add_library(paintedwall::app ALIAS paintedwall_app)
target_link_libraries(paintedwall_app PRIVATE nlohmann_json::nlohmann_json paintedwall::clock paintedwall::svg)
# The session the shell runs in, what Painted Wall's window is over a running game, where frame
# generation, a game's scaling and the night light are switched, and the machine's services (power,
# session mode, Bluetooth, the backlight, the desktop's night light) and how the keyboard types
# into the game: Gamescope, logind, BlueZ and KDE on Linux; on Windows the desktop's windows
# and the shell's window raised over a game; on macOS the same, except that a Wine game's windows
# are hosted inside the shell's (CALayerHost, docs/plans/mac-wine-embed.md) and typed into through
# its socket; on Android the shell's Activity brought in front of the runner's.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(paintedwall_app PRIVATE shell_session_gamescope.cpp game_overlay_gamescope.cpp
        game_presentation_gamescope.cpp night_light_gamescope.cpp desktop_night_kde.cpp
        host_services_linux.cpp game_typing_gamescope.cpp web_browser_gamescope.cpp)
    target_link_libraries(paintedwall_app PRIVATE paintedwall::session PUBLIC paintedwall::host)
elseif(ANDROID)
    target_sources(paintedwall_app PRIVATE shell_session_android.cpp game_overlay_activity_task.cpp
        game_presentation_none.cpp night_light_none.cpp host_services_none.cpp game_typing_none.cpp web_browser_none.cpp)
elseif(APPLE)
    target_sources(paintedwall_app PRIVATE shell_session_desktop.cpp game_overlay_layer_host.mm
        game_presentation_none.cpp night_light_none.cpp host_services_none.cpp
        game_typing_layer_host.cpp web_browser_none.cpp)
    set_source_files_properties(game_overlay_layer_host.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(paintedwall_app PRIVATE "-framework AppKit" "-framework QuartzCore")
elseif(WIN32)
    target_sources(paintedwall_app PRIVATE shell_session_desktop.cpp game_overlay_raised_window.cpp
        game_presentation_none.cpp night_light_none.cpp host_services_none.cpp game_typing_none.cpp web_browser_none.cpp)
endif()
# Frame generation for a game played from another Painted Wall: the Gamescope fork's framegen on a
# Vulkan device of its own where frame_gen is built (docs/plans/remote-frame-generation.md).
if(TARGET paintedwall::frame_gen)
    target_sources(paintedwall_app PRIVATE remote_frame_gen_vulkan.cpp)
    target_link_libraries(paintedwall_app PRIVATE paintedwall::frame_gen)
else()
    target_sources(paintedwall_app PRIVATE remote_frame_gen_none.cpp)
endif()
# The system volume: AudioManager through the Activity on Android, the desktop's mixer program
# elsewhere. The interface's content insets come from the Activity there, SDL's safe area
# elsewhere; only the Activity turns the screen for the shell. Folders are picked with Android's
# document tree picker there, on Painted Wall's own card elsewhere.
if(ANDROID)
    target_sources(paintedwall_app PRIVATE volume_detect_android.cpp system_folder_picker_android.cpp
        content_insets_android.cpp screen_orientation_android.cpp)
    target_link_libraries(paintedwall_app PRIVATE paintedwall::android)
else()
    target_sources(paintedwall_app PRIVATE volume_detect_mixer.cpp system_folder_picker_none.cpp
        content_insets_sdl.cpp screen_orientation_none.cpp)
endif()
# How a game's exit status says it crashed: a signal on POSIX, an exception code on Windows.
if(WIN32)
    target_sources(paintedwall_app PRIVATE game_end_win32.cpp)
else()
    target_sources(paintedwall_app PRIVATE game_end_posix.cpp)
endif()
target_include_directories(paintedwall_app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
# The version About shows: a release passes PAINTEDWALL_VERSION, else git describes the checkout each
# build.
set(PAINTEDWALL_VERSION_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/build_version.hpp")
add_custom_target(paintedwall_build_version
    COMMAND "${CMAKE_COMMAND}" -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
            -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/build_version.hpp.in
            -DOUTPUT=${PAINTEDWALL_VERSION_HEADER} "-DPAINTEDWALL_VERSION=${PAINTEDWALL_VERSION}"
            -P "${CMAKE_SOURCE_DIR}/cmake/BuildVersion.cmake"
    BYPRODUCTS "${PAINTEDWALL_VERSION_HEADER}"
    COMMENT "Reading the build version"
    VERBATIM)
add_dependencies(paintedwall_app paintedwall_build_version)
target_include_directories(paintedwall_app PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(paintedwall_app
    PUBLIC
        paintedwall::library
        paintedwall::giveaways
        paintedwall::plugin
        paintedwall::artwork
        paintedwall::audio
        paintedwall::settings
        paintedwall::ui
        paintedwall::device
        paintedwall::pad
        paintedwall::launch
        paintedwall::secrets
        paintedwall::fileio
        paintedwall::steam
        paintedwall::display
        paintedwall::lan
        paintedwall::save_sync
        paintedwall::profiles
        paintedwall::retro_saves
        paintedwall::stream
        paintedwall::online
        paintedwall::touch
        gpu2d::render
        gpu2d::ui
        lucent::lucent
)
target_compile_features(paintedwall_app PUBLIC cxx_std_20)