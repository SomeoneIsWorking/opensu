# The Epic Games plugin (docs/plans/integrations-and-android-as-plugins.md): a program openSU runs, not part of it.
set(OPENSU_EPIC_VERSION "0.1.0")

add_library(opensu_epic STATIC session.cpp owned_games.cpp epic_plugin.cpp digest.cpp
    manifest.cpp download.cpp installs.cpp legendary.cpp game_start.cpp save_build.cpp cloud_saves.cpp achievements.cpp)
add_library(opensu::epic ALIAS opensu_epic)
if(WIN32)
    target_sources(opensu_epic PRIVATE own_folders_win32.cpp)
    target_link_libraries(opensu_epic PRIVATE ole32 shell32)
else()
    target_sources(opensu_epic PRIVATE own_folders_posix.cpp)
endif()
set_target_properties(opensu_epic PROPERTIES VERSION "${OPENSU_EPIC_VERSION}")
target_include_directories(opensu_epic PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_epic
    PUBLIC opensu::achievements opensu::content opensu::net nlohmann_json::nlohmann_json
    PRIVATE opensu::plugin_sdk opensu::clock opensu::fileio opensu::zip lucent::lucent OpenSSL::Crypto)
target_compile_definitions(opensu_epic PRIVATE OPENSU_EPIC_VERSION="${OPENSU_EPIC_VERSION}")
target_compile_features(opensu_epic PUBLIC cxx_std_20)
opensu_warnings(opensu_epic)

# `folder` with the manifest and `target`, its program: the whole plugin, as a player adds it.
function(opensu_epic_folder target folder)
    get_target_property(OPENSU_EPIC_PROGRAM ${target} OUTPUT_NAME)
    get_target_property(OPENSU_EPIC_VERSION opensu_epic VERSION)
    configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/plugin.json.in" "${folder}/plugin.json" @ONLY)
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${folder}")
    opensu_utf8_paths(${target})
endfunction()

add_executable(opensu_epic_plugin main.cpp)
set_target_properties(opensu_epic_plugin PROPERTIES OUTPUT_NAME opensu-epic)
if(APPLE)
    # Packed, its libraries lie beside it (tools/package/macos/plugin.py).
    set_target_properties(opensu_epic_plugin PROPERTIES
        INSTALL_RPATH "@executable_path" BUILD_WITH_INSTALL_RPATH TRUE)
endif()
target_link_libraries(opensu_epic_plugin PRIVATE opensu::epic)
opensu_warnings(opensu_epic_plugin)
opensu_epic_folder(opensu_epic_plugin "${CMAKE_CURRENT_BINARY_DIR}/epic")
