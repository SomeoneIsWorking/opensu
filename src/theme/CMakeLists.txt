# Interface themes as folders of data (docs/design/interface-themes.md) and the folder rule every
# kind of theme follows: pure, so tests link it alone.
add_library(paintedwall_theme STATIC theme_folders.cpp interface_theme.cpp interface_themes.cpp)
add_library(paintedwall::theme ALIAS paintedwall_theme)
target_include_directories(paintedwall_theme PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_theme PUBLIC paintedwall::settings
    PRIVATE nlohmann_json::nlohmann_json lucent::lucent)
target_compile_features(paintedwall_theme PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_theme)
