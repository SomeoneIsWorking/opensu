add_library(opensu_library STATIC
    game.cpp
    rom_tree.cpp
    catalog.cpp
    catalog_loader.cpp
    steam.cpp
    fumarole_installs.cpp fumarole_workshop.cpp fumarole_lines.cpp fumarole_friends.cpp
    lossless_scaling.cpp
    epic.cpp epic_achievements.cpp
    install_log.cpp
    gog.cpp
    gog_auth.cpp
    gog_token.cpp
    gogdl_auth.cpp
    gog_builds.cpp gog_content.cpp gog_download.cpp gog_achievements.cpp gog_cloud.cpp
    gog_game_client.cpp
    gog_installs.cpp
    roms.cpp
    rom_systems.cpp
    rom_titles.cpp
    param_sfo.cpp
    dump_info.cpp
    switch_crypto.cpp
    switch_keys.cpp
    switch_package.cpp
    switch_nca.cpp
    switch_info.cpp
    arcade_names.cpp
    rom_checks.cpp
    romset_dat.cpp
    romset_dats.cpp
    romset_conversions.cpp
    romset_convert.cpp
    romset_lists.cpp
    romset_match.cpp
    shelf.cpp
    library_query.cpp
    shelf_order.cpp
    shelf_rows.cpp
    home_choices.cpp
    player_folders.cpp game_filter.cpp
    play_history.cpp
    play_time.cpp
    emulator_game_list.cpp
    game_saves.cpp switch_saves.cpp mgba_saves.cpp ps1_cards.cpp save_formats.cpp
    save_copy.cpp ini_file.cpp emulator_launch_config.cpp cemu_pads.cpp
    dolphin_config.cpp
    mgba_config.cpp
    yuzu_config.cpp
    ryujinx_config.cpp
    qt_config_ini.cpp
    azahar_config.cpp
    pcsx2_config.cpp
    melonds_config.cpp
    rpcs3_config.cpp
    sdl_pad_ini.cpp
    duckstation_config.cpp
    xemu_config.cpp
    shadps4_config.cpp
    shell_link.cpp game_folder.cpp flatpak_watch.cpp mac_bundle.cpp mac_app_entry.cpp pe_resources.cpp steam_items.cpp steam_achievements.cpp retro_achievements.cpp steam_facts.cpp steam_store_search.cpp
    emulator_choice.cpp linked_play.cpp
    text_fold.cpp
    sections.cpp
    titles.cpp title_match.cpp
    game_builds.cpp
    version_defaults.cpp
    named_art.cpp port_games.cpp
    emulators.cpp
    emulator_catalog.cpp
    emulator_release.cpp release_index.cpp
    shader_pack.cpp
    visual_presets.cpp
    wii_controls.cpp
    setup_windows.cpp
    downloaded_emulators.cpp
    libretro_cores.cpp
    core_bios.cpp
    appimage_runtime.cpp
    wine.cpp android_wine.cpp
    ge_proton.cpp lutris_config.cpp lutris_prefix.cpp
    steam_appinfo.cpp
    steam_compat.cpp
    umu_launcher.cpp umu_database.cpp proton_prefix.cpp game_fixes.cpp shell_word.cpp
    runtime_archive.cpp
    core_system_files.cpp
    own_games.cpp own_games_command.cpp
    game_identify.cpp game_matches.cpp
    steam_shortcuts.cpp
    match_pick.cpp name_pick.cpp launch_options.cpp web_lookup.cpp emulator_sources.cpp
    lutris_games.cpp
)
add_library(opensu::library ALIAS opensu_library)
target_link_libraries(opensu_library PRIVATE nlohmann_json::nlohmann_json)
# Whether legendary and gogdl run here, and whether the player can add games of their own: on the
# desktop, not on Android. What the ROM scan walks:
# the filesystem, and on Android also the folders picked through the system picker. Which
# Android apps are installed: none off Android. Whether the store openSU came from allows adult games.
if(ANDROID)
    target_sources(opensu_library PRIVATE cli_stores_none.cpp add_game_offer_none.cpp rom_tree_documents.cpp
        android_apps_android.cpp adult_games_android.cpp)
    target_link_libraries(opensu_library PRIVATE opensu::android)
else()
    target_sources(opensu_library PRIVATE cli_stores_desktop.cpp rom_tree_files.cpp android_apps_none.cpp
        adult_games_shown.cpp)
endif()
# What Add a game offers: no Lutris on Windows or macOS, nothing on Android.
if(WIN32 OR APPLE)
    target_sources(opensu_library PRIVATE add_game_offer_desktop.cpp)
elseif(NOT ANDROID)
    target_sources(opensu_library PRIVATE add_game_offer_linux.cpp)
endif()
# Where RetroArch and the system put cores: Linux's folders; elsewhere openSU's downloads only.
# Where Steam installs itself and how its games run: the home folder and the reaper on Linux, the
# registry and the install folder on Windows, Application Support and the install folder on macOS.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(opensu_library PRIVATE core_search_linux.cpp steam_host_linux.cpp)
elseif(WIN32)
    target_sources(opensu_library PRIVATE core_search_none.cpp steam_host_win32.cpp)
elseif(APPLE)
    target_sources(opensu_library PRIVATE core_search_none.cpp steam_host_darwin.cpp)
else()
    target_sources(opensu_library PRIVATE core_search_none.cpp steam_host_none.cpp)
endif()
target_include_directories(opensu_library PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_library
    PUBLIC opensu::vdf
        opensu::achievements
        opensu::setting_layers
        opensu::retro_saves
        opensu::config
        opensu::net
        opensu::signed_feed
        opensu::secrets
    PRIVATE chdr-static opensu::rcheevos opensu::clock opensu::command opensu::content opensu::fileio opensu::zip lucent::lucent lucent::wine_prefix OpenSSL::Crypto
        PkgConfig::SQLITE3
)
target_compile_features(opensu_library PUBLIC cxx_std_20)
# The libretro buildbot's nightly folder, core suffix and build name for the OS and CPU built for.
set(opensu_buildbot "https://buildbot.libretro.com/nightly")
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" opensu_cpu)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND opensu_cpu MATCHES "^(x86_64|amd64)$")
    set(opensu_core_folder "${opensu_buildbot}/linux/x86_64/latest/")
    set(opensu_core_build "linux-x86_64")
    set(opensu_core_suffix ".so")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows" AND opensu_cpu MATCHES "^(x86_64|amd64)$")
    set(opensu_core_folder "${opensu_buildbot}/windows/x86_64/latest/")
    set(opensu_core_build "windows-x86_64")
    set(opensu_core_suffix ".dll")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND opensu_cpu MATCHES "^(arm64|aarch64)$")
    set(opensu_core_folder "${opensu_buildbot}/apple/osx/arm64/latest/")
    set(opensu_core_build "macos-arm64")
    set(opensu_core_suffix ".dylib")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Android" AND CMAKE_ANDROID_ARCH_ABI MATCHES "^(arm64-v8a|armeabi-v7a|x86_64)$")
    set(opensu_core_folder "${opensu_buildbot}/android/latest/${CMAKE_ANDROID_ARCH_ABI}/")
    set(opensu_core_build "android-${CMAKE_ANDROID_ARCH_ABI}")
    set(opensu_core_suffix "_android.so")
else()
    message(FATAL_ERROR "The libretro buildbot folder for ${CMAKE_SYSTEM_NAME} on "
        "${CMAKE_SYSTEM_PROCESSOR} is not known; add it to src/library/CMakeLists.txt")
endif()
# Which store builds run here (`store_builds.hpp`): Windows runs its own, Linux its own and Windows
# ones under Wine, macOS its own and Windows ones under a Mac Wine build in openSU's runners folder.
if(WIN32)
    set(opensu_windows_builds_native 1)
    set(opensu_windows_builds_run 1)
    set(opensu_gog_own_platform "windows")
    set(opensu_gog_platforms_text "Windows")
elseif(APPLE)
    set(opensu_windows_builds_native 0)
    set(opensu_windows_builds_run 1)
    set(opensu_gog_own_platform "osx")
    set(opensu_gog_platforms_text "macOS or Windows")
else()
    set(opensu_windows_builds_native 0)
    set(opensu_windows_builds_run 1)
    set(opensu_gog_own_platform "linux")
    set(opensu_gog_platforms_text "Linux or Windows")
endif()
target_compile_definitions(opensu_library PUBLIC
    OPENSU_CORE_BUILDBOT_FOLDER="${opensu_core_folder}"
    OPENSU_CORE_LIBRARY_SUFFIX="${opensu_core_suffix}"
    OPENSU_CORE_BUILD="${opensu_core_build}"
    OPENSU_WINDOWS_BUILDS_NATIVE=${opensu_windows_builds_native}
    OPENSU_WINDOWS_BUILDS_RUN=${opensu_windows_builds_run}
    OPENSU_GOG_OWN_PLATFORM="${opensu_gog_own_platform}"
    OPENSU_GOG_PLATFORMS_TEXT="${opensu_gog_platforms_text}")
