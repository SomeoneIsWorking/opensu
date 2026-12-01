# The saves of the games installed here shared with targets: paired Painted Walls (their target is the
# LAN's), a folder or a WebDAV share sealed with the player's passphrase; the record of what was
# synced and the bundle saves travel in. Epic games' saves through legendary's cloud sync.
add_library(paintedwall_save_sync STATIC save_versions.cpp save_bundle.cpp save_sync.cpp
            folder_share.cpp webdav_share.cpp share_target.cpp epic_cloud.cpp)
add_library(paintedwall::save_sync ALIAS paintedwall_save_sync)
target_include_directories(paintedwall_save_sync PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_save_sync
    PUBLIC paintedwall::library paintedwall::net paintedwall::secrets lucent::lucent nlohmann_json::nlohmann_json
    PRIVATE paintedwall::clock paintedwall::command paintedwall::fileio paintedwall::retro_saves)
target_compile_features(paintedwall_save_sync PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_save_sync)
