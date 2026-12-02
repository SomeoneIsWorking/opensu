# Which device the player last used, and the keys the shell binds. Pure, so tests link it alone.
add_library(paintedwall_input STATIC last_device.cpp keyboard_bindings.cpp key_names.cpp shortcuts.cpp shortcut_chord.cpp button_map.cpp chord_set.cpp mapping_scopes.cpp pad_chords.cpp guide_stand_in.cpp edge_swipe.cpp keyboard_style.cpp)
add_library(paintedwall::input ALIAS paintedwall_input)
target_include_directories(paintedwall_input PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_input PUBLIC paintedwall::pad paintedwall::setting_layers)
target_compile_features(paintedwall_input PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_input)
