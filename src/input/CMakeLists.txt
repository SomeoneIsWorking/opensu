# Which device the player last used, and the keys the shell binds. Pure, so tests link it alone.
add_library(opensu_input STATIC last_device.cpp remote_ok.cpp keyboard_bindings.cpp key_names.cpp shortcuts.cpp shortcut_chord.cpp button_map.cpp mouse_nudge.cpp gyro_pointer.cpp stick_pointer.cpp chord_set.cpp mapping_scopes.cpp pad_chords.cpp pad_gestures.cpp edge_swipe.cpp keyboard_style.cpp)
add_library(opensu::input ALIAS opensu_input)
target_include_directories(opensu_input PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_input PUBLIC opensu::pad opensu::setting_layers)
target_compile_features(opensu_input PUBLIC cxx_std_20)
opensu_warnings(opensu_input)
