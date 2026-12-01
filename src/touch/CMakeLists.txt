# The on-screen controls, shared by the runner's window and the shell's over a remote game.
add_library(paintedwall_touch STATIC touch_layer.cpp touch_art.cpp console_layout.cpp layout_parts.cpp shooter_keys.cpp arcade_layout.cpp panel_text.cpp label_face.cpp
    sdl_touch.cpp)
add_library(paintedwall::touch ALIAS paintedwall_touch)
target_include_directories(paintedwall_touch PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(paintedwall_touch
    PUBLIC paintedwall::pad paintedwall::svg paintedwall::setting_layers PkgConfig::SDL3 PkgConfig::GPU2D_SDL3_TTF lucent::lucent)
target_compile_features(paintedwall_touch PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_touch)
