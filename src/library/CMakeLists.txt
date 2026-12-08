add_library(paintedwall_library STATIC
    game.cpp
    rom_tree.cpp
    catalog.cpp
    catalog_loader.cpp
    steam.cpp
    fumarole_installs.cpp
    lossless_scaling.cpp
    epic.cpp
    install_log.cpp
    gog.cpp
    gog_auth.cpp
    gog_token.cpp
    gogdl_auth.cpp
    gog_builds.cpp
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
    romset_dat.cpp
    romset_dats.cpp
    romset_conversions.cpp
    romset_convert.cpp
    romset_lists.cpp
    romset_match.cpp
    shelf.cpp
    library_query.cpp
    home_choices.cpp
    player_folders.cpp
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
    shell_link.cpp game_folder.cpp flatpak_watch.cpp prism_instances.cpp mac_bundle.cpp pe_resources.cpp steam_items.cpp steam_tags.cpp
    emulator_choice.cpp linked_play.cpp
    text_fold.cpp
    sections.cpp
    titles.cpp
    version_defaults.cpp
    emulators.cpp
    emulator_catalog.cpp
    emulator_release.cpp
    shader_pack.cpp
    visual_presets.cpp
    wii_controls.cpp
    downloaded_emulators.cpp
    libretro_cores.cpp
    core_bios.cpp
    appimage_runtime.cpp
    wine.cpp
    ge_proton.cpp lutris_config.cpp lutris_wine.cpp
    steam_appinfo.cpp
    steam_compat.cpp
    umu_launcher.cpp umu_database.cpp
    runtime_archive.cpp
    core_system_files.cpp
    own_games.cpp own_games_command.cpp
    game_identify.cpp game_matches.cpp
    steam_shortcuts.cpp
    match_pick.cpp name_pick.cpp
    lutris_games.cpp
)
add_library(paintedwall::library ALIAS paintedwall_library)
target_link_libraries(paintedwall_library PRIVATE nlohmann_json::nlohmann_json)
# Whether legendary and gogdl run here, and whether the player can add games of their own: on the
# desktop, not on Android. What the ROM scan walks:
# the filesystem, and on Android also the folders picked through the system picker. Which
# Android apps are installed: none off Android.
if(ANDROID)
    target_sources(paintedwall_library PRIVATE cli_stores_none.cpp add_game_offer_none.cpp rom_tree_documents.cpp
        android_apps_android.cpp)
    target_link_libraries(paintedwall_library PRIVATE paintedwall::android)
else()
    target_sources(paintedwall_library PRIVATE cli_stores_desktop.cpp rom_tree_files.cpp android_apps_none.cpp)
endif()
# What Add a game offers: no Lutris on Windows or macOS, nothing on Android.
if(WIN32 OR APPLE)
    target_sources(paintedwall_library PRIVATE add_game_offer_desktop.cpp)
elseif(NOT ANDROID)
    target_sources(paintedwall_library PRIVATE add_game_offer_linux.cpp)
endif()
# Where RetroArch and the system put cores: Linux's folders; elsewhere Painted Wall's downloads only.
# Where Steam installs itself and how its games run: the home folder and the reaper on Linux, the
# registry and the install folder on Windows, Application Support and the install folder on macOS.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(paintedwall_library PRIVATE core_search_linux.cpp steam_host_linux.cpp)
elseif(WIN32)
    target_sources(paintedwall_library PRIVATE core_search_none.cpp steam_host_win32.cpp)
elseif(APPLE)
    target_sources(paintedwall_library PRIVATE core_search_none.cpp steam_host_darwin.cpp)
else()
    target_sources(paintedwall_library PRIVATE core_search_none.cpp steam_host_none.cpp)
endif()
target_include_directories(paintedwall_library PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_library
    PUBLIC paintedwall::vdf
        paintedwall::setting_layers
        paintedwall::retro_saves
        paintedwall::config
        paintedwall::net
        paintedwall::secrets
    PRIVATE paintedwall::clock paintedwall::command paintedwall::fileio paintedwall::zip lucent::lucent OpenSSL::Crypto
        PkgConfig::SQLITE3
)
target_compile_features(paintedwall_library PUBLIC cxx_std_20)
# The libretro buildbot's nightly folder, core suffix and build name for the OS and CPU built for.
set(paintedwall_buildbot "https://buildbot.libretro.com/nightly")
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" paintedwall_cpu)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND paintedwall_cpu MATCHES "^(x86_64|amd64)$")
    set(paintedwall_core_folder "${paintedwall_buildbot}/linux/x86_64/latest/")
    set(paintedwall_core_build "linux-x86_64")
    set(paintedwall_core_suffix ".so")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows" AND paintedwall_cpu MATCHES "^(x86_64|amd64)$")
    set(paintedwall_core_folder "${paintedwall_buildbot}/windows/x86_64/latest/")
    set(paintedwall_core_build "windows-x86_64")
    set(paintedwall_core_suffix ".dll")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND paintedwall_cpu MATCHES "^(arm64|aarch64)$")
    set(paintedwall_core_folder "${paintedwall_buildbot}/apple/osx/arm64/latest/")
    set(paintedwall_core_build "macos-arm64")
    set(paintedwall_core_suffix ".dylib")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Android" AND CMAKE_ANDROID_ARCH_ABI MATCHES "^(arm64-v8a|x86_64)$")
    set(paintedwall_core_folder "${paintedwall_buildbot}/android/latest/${CMAKE_ANDROID_ARCH_ABI}/")
    set(paintedwall_core_build "android-${CMAKE_ANDROID_ARCH_ABI}")
    set(paintedwall_core_suffix "_android.so")
else()
    message(FATAL_ERROR "The libretro buildbot folder for ${CMAKE_SYSTEM_NAME} on "
        "${CMAKE_SYSTEM_PROCESSOR} is not known; add it to src/library/CMakeLists.txt")
endif()
# Which store builds run here (`store_builds.hpp`): Windows runs its own, Linux its own and Windows
# ones under Wine, macOS its own and Windows ones under a Mac Wine build in Painted Wall's runners folder.
if(WIN32)
    set(paintedwall_windows_builds_native 1)
    set(paintedwall_windows_builds_run 1)
    set(paintedwall_gog_own_platform "windows")
    set(paintedwall_gog_platforms_text "Windows")
elseif(APPLE)
    set(paintedwall_windows_builds_native 0)
    set(paintedwall_windows_builds_run 1)
    set(paintedwall_gog_own_platform "osx")
    set(paintedwall_gog_platforms_text "macOS or Windows")
else()
    set(paintedwall_windows_builds_native 0)
    set(paintedwall_windows_builds_run 1)
    set(paintedwall_gog_own_platform "linux")
    set(paintedwall_gog_platforms_text "Linux or Windows")
endif()
target_compile_definitions(paintedwall_library PUBLIC
    PAINTEDWALL_CORE_BUILDBOT_FOLDER="${paintedwall_core_folder}"
    PAINTEDWALL_CORE_LIBRARY_SUFFIX="${paintedwall_core_suffix}"
    PAINTEDWALL_CORE_BUILD="${paintedwall_core_build}"
    PAINTEDWALL_WINDOWS_BUILDS_NATIVE=${paintedwall_windows_builds_native}
    PAINTEDWALL_WINDOWS_BUILDS_RUN=${paintedwall_windows_builds_run}
    PAINTEDWALL_GOG_OWN_PLATFORM="${paintedwall_gog_own_platform}"
    PAINTEDWALL_GOG_PLATFORMS_TEXT="${paintedwall_gog_platforms_text}")
