# Interface themes as folders of data (docs/design/interface-themes.md) and the folder rule every
# kind of theme follows: pure, so tests link it alone.
add_library(opensu_theme STATIC theme_folders.cpp interface_theme.cpp interface_themes.cpp
            contrast.cpp game_colours.cpp)
add_library(opensu::theme ALIAS opensu_theme)
target_include_directories(opensu_theme PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(opensu_theme PUBLIC opensu::sound_set opensu::interface_style
    PRIVATE nlohmann_json::nlohmann_json lucent::lucent)
target_compile_features(opensu_theme PUBLIC cxx_std_20)
opensu_warnings(opensu_theme)

# A theme's script and the check that runs it, apart from the tokens so what only reads themes
# needs no Lua.
add_library(opensu_theme_script STATIC theme_script.cpp theme_check.cpp)
add_library(opensu::theme_script ALIAS opensu_theme_script)
target_link_libraries(opensu_theme_script PUBLIC opensu::theme PRIVATE opensu::lua_runtime)
target_compile_features(opensu_theme_script PUBLIC cxx_std_20)
opensu_warnings(opensu_theme_script)

# The themes the themes' own repository offers, and the folders they are installed in.
add_library(opensu_theme_catalogue STATIC theme_catalogue.cpp installed_themes.cpp)
add_library(opensu::theme_catalogue ALIAS opensu_theme_catalogue)
target_link_libraries(opensu_theme_catalogue PUBLIC opensu::theme opensu::net
    PRIVATE opensu::theme_script opensu::fileio opensu::secrets lucent::lucent
        nlohmann_json::nlohmann_json)
target_compile_features(opensu_theme_catalogue PUBLIC cxx_std_20)
opensu_warnings(opensu_theme_catalogue)
