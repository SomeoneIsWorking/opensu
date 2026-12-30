# The home grid's model: layout, focus and motion. Pure, so tests link it alone.
add_library(opensu_grid STATIC home_layout.cpp grid_focus.cpp tile_motion.cpp tile_geometry.cpp list_layout.cpp showcase_layout.cpp wall_layout.cpp split_layout.cpp cover_wall.cpp icon_size.cpp)
add_library(opensu::grid ALIAS opensu_grid)
target_include_directories(opensu_grid PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
# The toolkit's focus directions.
target_link_libraries(opensu_grid PUBLIC gpu2d::ui)
target_compile_features(opensu_grid PUBLIC cxx_std_20)
opensu_warnings(opensu_grid)

# The button glyphs and what draws with them: the hint row, round shapes, the interface's text and
# the panels' fade. The keyboard and the shell draw with them.
add_library(opensu_glyphs STATIC button_glyph.cpp hint_row.cpp round_shape.cpp interface_text.cpp panel_fade.cpp)
add_library(opensu::glyphs ALIAS opensu_glyphs)
target_include_directories(opensu_glyphs PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_glyphs PUBLIC opensu::grid opensu::input gpu2d::render gpu2d::ui
    PRIVATE lucent::lucent)
target_compile_features(opensu_glyphs PUBLIC cxx_std_20)
opensu_warnings(opensu_glyphs)

# The interface theme's tokens as the toolkit's theme and the painters' colours, and the palette in
# the focused game's.
add_library(opensu_ui_theme STATIC interface_theme.cpp game_tint.cpp)
add_library(opensu::ui_theme ALIAS opensu_ui_theme)
target_include_directories(opensu_ui_theme PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_ui_theme PUBLIC opensu::theme gpu2d::ui)
target_compile_features(opensu_ui_theme PUBLIC cxx_std_20)
opensu_warnings(opensu_ui_theme)

# The on-screen keyboard: its model, its painter and what the pad's buttons do on it, and its form for
# fingers over a game. The shell and the input method (opensu-input-method) link it.
add_library(opensu_keyboard STATIC on_screen_keyboard.cpp on_screen_keyboard_painter.cpp keyboard_buttons.cpp
        keyboard_letters.cpp keyboard_language.cpp touch_keyboard.cpp touch_keyboard_painter.cpp)
add_library(opensu::keyboard ALIAS opensu_keyboard)
target_include_directories(opensu_keyboard PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_keyboard PUBLIC opensu::glyphs opensu::grid opensu::ui_theme)
target_compile_features(opensu_keyboard PUBLIC cxx_std_20)
opensu_warnings(opensu_keyboard)
opensu_shell_part()

# The chrome's models: top bar sizing, clock text, battery icon choice, the chord list and the mapping editor. Pure, so tests link it alone.
add_library(opensu_hud_model STATIC top_bar_metrics.cpp top_bar_layout.cpp corner_hints.cpp clock_text.cpp battery_icon.cpp
    section_view.cpp dock_metrics.cpp dock_motion.cpp
    breadcrumbs.cpp game_details.cpp version_names.cpp
    setting_row.cpp size_text.cpp moment_text.cpp message_text.cpp folder_chooser.cpp volume_osd.cpp unlock_notice.cpp chord_hint.cpp
    mapping_board_layout.cpp mapping_page.cpp icon_catalogue.cpp runner_mark.cpp)
add_library(opensu::hud_model ALIAS opensu_hud_model)
target_include_directories(opensu_hud_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_hud_model PUBLIC opensu::grid opensu::keyboard opensu::library opensu::input
    PRIVATE opensu::clock opensu::fileio)
target_compile_features(opensu_hud_model PUBLIC cxx_std_20)
opensu_warnings(opensu_hud_model)

add_library(opensu_ui STATIC
    shell.cpp home_style.cpp home_grid.cpp showcase.cpp showcase_words.cpp split.cpp split_words.cpp game_page_facts.cpp empty_shelf.cpp wall.cpp wall_rail.cpp home_places.cpp scene_art.cpp logo_backing.cpp cover_painter.cpp night_colours.cpp script_art.cpp status_line.cpp control_mark.cpp place_mark.cpp shelf_tiles.cpp tile_content.cpp home_dock.cpp chrome_panel.cpp top_bar_chrome.cpp corner_hints_chrome.cpp edge_guide_chrome.cpp touch_button.cpp keyboard_chrome.cpp mapping_chrome.cpp panel_inks.cpp hud.cpp breadcrumb_painter.cpp launcher_badges.cpp vector_icon.cpp status_pill.cpp battery_painter.cpp progress_spinner.cpp glass.cpp settled_lines.cpp tile_painter.cpp console_art.cpp page_pill.cpp page_arrow.cpp
    tile_artwork.cpp dock_painter.cpp list_painter.cpp
    volume_osd_painter.cpp unlock_notice_painter.cpp chord_hint_painter.cpp stream_meter_painter.cpp
    mapping_page_painter.cpp
    code_block.cpp interface_input.cpp interface_prompts.cpp screen_stack.cpp row_widgets.cpp person_card.cpp chat_bubble.cpp style_picker.cpp icon_widgets.cpp status_marks.cpp pad_preview.cpp page_frame.cpp screen_images.cpp image_view.cpp picture_header.cpp progress_screen.cpp entry_screen.cpp authentication_screen.cpp offer_card.cpp pad_card.cpp pad_look.cpp
    platform.cpp)
add_library(opensu::ui ALIAS opensu_ui)
target_include_directories(opensu_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_ui
    PUBLIC opensu::grid opensu::keyboard opensu::hud_model opensu::library opensu::device opensu::input opensu::artwork
        opensu::config opensu::svg opensu::theme opensu::theme_script opensu::ui_theme opensu::stream_meter gpu2d::render gpu2d::ui
    PRIVATE lucent::lucent
)
target_compile_features(opensu_ui PUBLIC cxx_std_20)
opensu_warnings(opensu_ui)
