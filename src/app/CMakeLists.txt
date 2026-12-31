add_library(opensu_app STATIC shell_app.cpp shell_probes.cpp frame_timing.cpp game_backdrop.cpp wine_runners.cpp prefix_updates.cpp plugin_service.cpp plugin_settings.cpp emulator_downloads.cpp emulator_settings.cpp steam_library_settings.cpp rom_folder_settings.cpp game_folder_settings.cpp artwork_delivery.cpp path_editor.cpp path_choice.cpp guest_files.cpp host_files.cpp file_request_controller.cpp folder_chooser_screen.cpp settings_controller.cpp settings_groups.cpp settings_screen.cpp shelf_options.cpp filter_rows.cpp library_filters.cpp preferences.cpp player_files.cpp panel_flow.cpp play_wait.cpp search_controller.cpp search_screen.cpp context_menu_controller.cpp context_menu_screen.cpp shell_frame.cpp shell_window.cpp shell_tray.cpp window_away.cpp sdl_log.cpp sdl_keys.cpp details_controller.cpp game_versions.cpp details_screen.cpp save_copy_controller.cpp save_copy_screen.cpp shared_saves.cpp save_sharing.cpp save_settings.cpp breadcrumb_trail.cpp home_screen.cpp home_shelf.cpp listed_library.cpp control_channel.cpp control_token.cpp install_job.cpp plugin_install_job.cpp plugin_account_job.cpp plugin_cloud.cpp job_questions.cpp steam_install_job.cpp cli_install_job.cpp epic_install_job.cpp fumarole_install_job.cpp gog_install_job.cpp installs.cpp peer_installs.cpp install_elsewhere.cpp install_games_controller.cpp install_games_screen.cpp uninstall_job.cpp uninstall_prompt.cpp steam_update_job.cpp update_request.cpp launcher_status.cpp sign_in.cpp heroic_logins.cpp volume_control.cpp screen_sound.cpp screen_resolution.cpp tv_controls.cpp hidden_game_sound.cpp background_games.cpp shortcut_editor.cpp shortcut_router.cpp shortcut_settings.cpp browser_shortcuts.cpp wine_settings.cpp chord_capture.cpp mapping_choices.cpp mapping_binding.cpp mapping_editor.cpp pad_owner.cpp pad_mouse.cpp mouse_mode.cpp setup_window_follow.cpp pointing_pads.cpp wii_remote_settings.cpp pad_calibration_flow.cpp trigger_follow.cpp gyro_calibration.cpp pad_check_screen.cpp ring_light_settings.cpp focus_follow.cpp edge_touch.cpp control_bridge.cpp brightness_control.cpp audio_devices.cpp bluetooth_session.cpp wifi_session.cpp controller_roster.cpp devices_controller.cpp retro_session.cpp runner_relay.cpp retro_launch.cpp bezel_folder.cpp game_settings.cpp layered_settings.cpp look_parts.cpp layered_editor.cpp override_words.cpp setting_sheet.cpp core_option_store.cpp port_session.cpp port_online.cpp port_invites.cpp given_files.cpp given_port.cpp game_presentation.cpp layer_settings.cpp night_light.cpp shader_preset_tree.cpp game_end.cpp guide_menu_controller.cpp guide_menu_screen.cpp system_controls.cpp power_control.cpp quick_layout.cpp quick_settings_panel.cpp quick_setting_picker.cpp shelf_panel_screen.cpp game_screen.cpp machine_status.cpp battery_warning.cpp lost_games.cpp keyboard_pad.cpp root_install_controller.cpp session_mode_words.cpp root_helper_words.cpp polkit_prompt_controller.cpp launch_mailbox.cpp route_ask.cpp start_ways_screen.cpp download_hold.cpp download_wait.cpp downloads_board.cpp downloads_controller.cpp downloads_screen.cpp now_playing_controller.cpp now_playing_screen.cpp task_board.cpp task_sampler.cpp game_launch.cpp embed_socket.cpp integrations_in_force.cpp integration_options.cpp integration_settings.cpp integration_switch.cpp lan_service.cpp lan_door.cpp lan_drive.cpp nearby_copy.cpp lan_settings.cpp player_profiles.cpp profile_settings.cpp lan_roms.cpp copy_places.cpp lan_profiles.cpp lan_login_asks.cpp peer_question.cpp lan_netplay.cpp netplay_run.cpp online_play.cpp online_screen.cpp lobby_screen.cpp remote_play.cpp remote_picture.cpp hosted_picture.cpp hosted_input.cpp browser_pad.cpp loop_cost.cpp loop_rest.cpp screen_off.cpp screenshots.cpp opening_splash.cpp together_questions.cpp passed_asks.cpp launch_questions.cpp close_asks.cpp busy_host.cpp remote_input.cpp remote_touch.cpp library_additions.cpp folder_controller.cpp row_page_screen.cpp integration_wizard.cpp fumarole_sign_in.cpp fumarole_qr_screen.cpp steamgriddb_account.cpp artwork_settings.cpp interface_sounds.cpp interface_sound_settings.cpp interface_theme_settings.cpp interface_size_setting.cpp menu_music.cpp cover_picker_controller.cpp cover_picker_screen.cpp remote_actions.cpp steamgriddb_covers.cpp remote_cover_offers.cpp giveaways_controller.cpp giveaways_screen.cpp themes_controller.cpp themes_screen.cpp offer_claim.cpp own_games_controller.cpp achievement_book.cpp agent_access.cpp link_keeper.cpp achievement_watch.cpp achievements_controller.cpp achievements_screen.cpp achievement_settings.cpp online_achievements.cpp retroachievements_account.cpp launch_options_prompt.cpp app_entry_controller.cpp play_handover.cpp import_picks.cpp import_picks_screen.cpp game_match_controller.cpp game_match_screen.cpp game_page.cpp updates_controller.cpp updates_pane.cpp workshop_service.cpp workshop_launch.cpp workshop_refresh.cpp workshop_controller.cpp workshop_screen.cpp mods_controller.cpp mods_screen.cpp mod_browser.cpp mod_browse_screen.cpp fumarole_session.cpp friends_service.cpp message_notices.cpp notification_settings.cpp friends_controller.cpp friends_screen.cpp)
add_library(opensu::app ALIAS opensu_app)
target_link_libraries(opensu_app PRIVATE nlohmann_json::nlohmann_json opensu::clock opensu::svg)
target_link_libraries(opensu_app PUBLIC opensu::update opensu::achievements opensu::next_screen opensu::power_limits PRIVATE opensu::rcheevos)
# The session the shell runs in, what openSU's window is over a running game, where frame
# generation, a game's scaling and the night light are switched, and the machine's services (power,
# session mode, Bluetooth, the backlight, the desktop's night light) and how the keyboard types
# into the game: Gamescope, logind, BlueZ and KDE on Linux; on Windows the desktop's windows
# and the shell's window raised over a game; on macOS the same, except that a Wine game's windows
# are hosted inside the shell's (CALayerHost, docs/plans/mac-wine-embed.md) and typed into through
# its socket; on Android the shell's Activity brought in front of the runner's.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(opensu_app PRIVATE shell_session_gamescope.cpp game_overlay_gamescope.cpp
        game_presentation_gamescope.cpp night_light_gamescope.cpp screen_power_gamescope.cpp desktop_night_kde.cpp
        host_services_linux.cpp session_file_requests.cpp game_typing_gamescope.cpp game_mouse_gamescope.cpp web_browser_gamescope.cpp stage_front_gamescope.cpp)
    target_link_libraries(opensu_app PRIVATE opensu::session opensu::tv PUBLIC opensu::host)
elseif(ANDROID)
    target_sources(opensu_app PRIVATE shell_session_android.cpp game_overlay_activity_task.cpp
        game_presentation_none.cpp night_light_none.cpp screen_power_none.cpp host_services_android.cpp game_typing_android.cpp game_mouse_none.cpp web_browser_none.cpp stage_front_none.cpp)
    target_link_libraries(opensu_app PRIVATE opensu::file_requests)
elseif(APPLE)
    target_sources(opensu_app PRIVATE shell_session_desktop.cpp game_overlay_layer_host.mm cocoa_input_wait.mm cocoa_held_buttons.mm desktop_window_away_mac.mm
        game_presentation_none.cpp night_light_none.cpp screen_power_none.cpp host_services_none.cpp
        game_typing_layer_host.cpp game_mouse_none.cpp web_browser_none.cpp stage_front_none.cpp)
    set_source_files_properties(game_overlay_layer_host.mm cocoa_input_wait.mm cocoa_held_buttons.mm desktop_window_away_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(opensu_app PRIVATE "-framework AppKit" "-framework QuartzCore")
elseif(WIN32)
    target_sources(opensu_app PRIVATE shell_session_desktop.cpp desktop_window_away_sdl.cpp game_overlay_raised_window.cpp
        game_presentation_none.cpp night_light_none.cpp screen_power_none.cpp host_services_none.cpp game_typing_none.cpp game_mouse_none.cpp web_browser_none.cpp stage_front_none.cpp)
endif()
# Frame generation for a game played from another openSU: the Gamescope fork's framegen on a
# Vulkan device of its own where frame_gen is built (docs/plans/remote-frame-generation.md).
if(TARGET opensu::frame_gen)
    target_sources(opensu_app PRIVATE remote_frame_gen_vulkan.cpp)
    target_link_libraries(opensu_app PRIVATE opensu::frame_gen)
else()
    target_sources(opensu_app PRIVATE remote_frame_gen_none.cpp)
endif()
# The system volume: AudioManager through the Activity on Android, the desktop's mixer program
# elsewhere. The interface's content insets come from the Activity there, SDL's safe area
# elsewhere; only the Activity turns the screen for the shell. Folders are picked with Android's
# document tree picker there, on openSU's own card elsewhere.
if(ANDROID)
    target_sources(opensu_app PRIVATE volume_detect_android.cpp system_folder_picker_android.cpp
        content_insets_android.cpp screen_orientation_android.cpp no_graphics_android.cpp download_notice_android.cpp)
    target_link_libraries(opensu_app PRIVATE opensu::android)
else()
    target_sources(opensu_app PRIVATE volume_detect_mixer.cpp system_folder_picker_none.cpp
        content_insets_sdl.cpp screen_orientation_none.cpp no_graphics_sdl.cpp download_notice_none.cpp)
endif()
# How a game's exit status says it crashed: a signal on POSIX, an exception code on Windows.
if(WIN32)
    target_sources(opensu_app PRIVATE game_end_win32.cpp)
else()
    target_sources(opensu_app PRIVATE game_end_posix.cpp)
endif()
target_include_directories(opensu_app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
# The version About shows: a release passes OPENSU_VERSION, else git describes the checkout each
# build.
set(OPENSU_VERSION_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/build_version.hpp")
add_custom_target(opensu_build_version
    COMMAND "${CMAKE_COMMAND}" -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
            -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/build_version.hpp.in
            -DOUTPUT=${OPENSU_VERSION_HEADER} "-DOPENSU_VERSION=${OPENSU_VERSION}"
            -P "${CMAKE_SOURCE_DIR}/cmake/BuildVersion.cmake"
    BYPRODUCTS "${OPENSU_VERSION_HEADER}"
    COMMENT "Reading the build version"
    VERBATIM)
add_dependencies(opensu_app opensu_build_version)
target_include_directories(opensu_app PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(opensu_app
    PUBLIC
        opensu::port
        opensu::library
        opensu::giveaways
        opensu::theme_catalogue
        opensu::signed_feed
        opensu::plugin
        opensu::artwork
        opensu::audio
        opensu::settings
        opensu::ui
        opensu::device
        opensu::pad
        opensu::launch
        opensu::secrets
        opensu::fileio
        opensu::steam
        opensu::display
        opensu::lan
        opensu::save_sync
        opensu::profiles
        opensu::retro_saves
        opensu::stream
        opensu::online
        opensu::touch
        gpu2d::render
        gpu2d::ui
        lucent::lucent
)
target_compile_features(opensu_app PUBLIC cxx_std_20)