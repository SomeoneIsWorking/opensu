# The home grid's model: layout, focus and motion. Pure, so tests link it alone.
add_library(paintedwall_grid STATIC home_layout.cpp grid_focus.cpp tile_motion.cpp tile_geometry.cpp rail_layout.cpp icon_size.cpp)
add_library(paintedwall::grid ALIAS paintedwall_grid)
target_include_directories(paintedwall_grid PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
# The toolkit's focus directions.
target_link_libraries(paintedwall_grid PUBLIC gpu2d::ui)
target_compile_features(paintedwall_grid PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_grid)

# The chrome's models: top bar sizing, clock text, battery icon choice, the chord list and the mapping editor. Pure, so tests link it alone.
add_library(paintedwall_hud_model STATIC top_bar_metrics.cpp top_bar_layout.cpp corner_hints.cpp clock_text.cpp battery_icon.cpp
    section_view.cpp dock_metrics.cpp dock_motion.cpp
    on_screen_keyboard.cpp panel_fade.cpp breadcrumbs.cpp game_details.cpp
    setting_row.cpp size_text.cpp moment_text.cpp folder_chooser.cpp volume_osd.cpp chord_hint.cpp
    mapping_board_layout.cpp mapping_page.cpp icon_catalogue.cpp runner_mark.cpp)
add_library(paintedwall::hud_model ALIAS paintedwall_hud_model)
target_include_directories(paintedwall_hud_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_hud_model PUBLIC paintedwall::grid paintedwall::library paintedwall::input
    PRIVATE paintedwall::clock paintedwall::fileio)
target_compile_features(paintedwall_hud_model PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_hud_model)

add_library(paintedwall_ui STATIC
    shell.cpp home_grid.cpp home_dock.cpp chrome_panel.cpp top_bar_chrome.cpp corner_hints_chrome.cpp edge_guide_chrome.cpp touch_button.cpp keyboard_chrome.cpp mapping_chrome.cpp hud.cpp breadcrumb_painter.cpp launcher_badges.cpp vector_icon.cpp status_pill.cpp progress_spinner.cpp glass.cpp tile_painter.cpp console_art.cpp page_pill.cpp page_arrow.cpp
    button_glyph.cpp tile_artwork.cpp dock_painter.cpp on_screen_keyboard_painter.cpp rail_painter.cpp
    round_shape.cpp
    volume_osd_painter.cpp chord_hint_painter.cpp stream_meter_painter.cpp
    mapping_page_painter.cpp hint_row.cpp
    interface_input.cpp interface_theme.cpp interface_text.cpp screen_stack.cpp row_widgets.cpp icon_widgets.cpp pad_preview.cpp page_frame.cpp screen_images.cpp image_view.cpp progress_screen.cpp entry_screen.cpp authentication_screen.cpp offer_card.cpp
    platform.cpp)
add_library(paintedwall::ui ALIAS paintedwall_ui)
target_include_directories(paintedwall_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_ui
    PUBLIC paintedwall::grid paintedwall::hud_model paintedwall::library paintedwall::device paintedwall::input paintedwall::artwork
        paintedwall::config paintedwall::svg paintedwall::theme paintedwall::stream_meter gpu2d::render gpu2d::ui
    PRIVATE lucent::lucent
)
target_compile_features(paintedwall_ui PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_ui)
