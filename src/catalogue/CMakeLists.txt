# What openSU's own repositories offer to download (themes, plugins): their signed indexes read, and the
# folders of what was installed.
add_library(opensu_catalogue STATIC entry.cpp installed_folders.cpp downloads.cpp)
add_library(opensu::catalogue ALIAS opensu_catalogue)
target_include_directories(opensu_catalogue PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(opensu_catalogue PUBLIC opensu::net
    PRIVATE opensu::fileio opensu::secrets lucent::lucent nlohmann_json::nlohmann_json)
target_compile_features(opensu_catalogue PUBLIC cxx_std_20)
opensu_warnings(opensu_catalogue)
