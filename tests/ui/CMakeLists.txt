foreach(name home_layout grid_focus tile_motion tile_geometry list_layout showcase_layout wall_layout split_layout cover_wall)
    add_executable(${name}_test ${name}_test.cpp)
    target_link_libraries(${name}_test PRIVATE opensu::grid)
    opensu_warnings(${name}_test)
    add_test(NAME ${name} COMMAND ${name}_test)
endforeach()

# The keyboard library alone, as the input method links it.
foreach(name on_screen_keyboard keyboard_buttons touch_keyboard)
    add_executable(${name}_test ${name}_test.cpp)
    target_link_libraries(${name}_test PRIVATE opensu::keyboard)
    opensu_warnings(${name}_test)
    add_test(NAME ${name} COMMAND ${name}_test)
endforeach()

foreach(name top_bar_metrics top_bar_layout corner_hints clock_text battery_icon dock_metrics dock_motion
             section_view panel_fade breadcrumbs game_details volume_osd unlock_notice chord_hint mapping_page)
    add_executable(${name}_test ${name}_test.cpp)
    target_link_libraries(${name}_test PRIVATE opensu::hud_model)
    opensu_warnings(${name}_test)
    add_test(NAME ${name} COMMAND ${name}_test)
endforeach()

target_link_libraries(game_details_test PRIVATE opensu::library)
target_compile_definitions(game_details_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")

add_executable(game_tint_test game_tint_test.cpp)
target_link_libraries(game_tint_test PRIVATE opensu::ui_theme)
opensu_warnings(game_tint_test)
add_test(NAME game_tint COMMAND game_tint_test)

add_executable(round_shape_test round_shape_test.cpp)
target_link_libraries(round_shape_test PRIVATE opensu::ui)
opensu_warnings(round_shape_test)
add_test(NAME round_shape COMMAND round_shape_test)

add_executable(platform_test platform_test.cpp)
target_link_libraries(platform_test PRIVATE opensu::ui)
opensu_warnings(platform_test)
add_test(NAME platform COMMAND platform_test)

add_executable(progress_spinner_test progress_spinner_test.cpp)
target_link_libraries(progress_spinner_test PRIVATE opensu::ui)
opensu_warnings(progress_spinner_test)
add_test(NAME progress_spinner COMMAND progress_spinner_test)

add_executable(vector_icon_test vector_icon_test.cpp)
target_link_libraries(vector_icon_test PRIVATE opensu::ui)
opensu_warnings(vector_icon_test)
add_test(NAME vector_icon COMMAND vector_icon_test "${CMAKE_SOURCE_DIR}/assets")

add_executable(runner_mark_test runner_mark_test.cpp)
target_link_libraries(runner_mark_test PRIVATE opensu::ui)
opensu_warnings(runner_mark_test)
add_test(NAME runner_mark COMMAND runner_mark_test)

add_executable(folder_chooser_test folder_chooser_test.cpp)
target_link_libraries(folder_chooser_test PRIVATE opensu::hud_model)
opensu_warnings(folder_chooser_test)
target_compile_definitions(folder_chooser_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME folder_chooser COMMAND folder_chooser_test)

add_executable(tile_artwork_test tile_artwork_test.cpp)
target_link_libraries(tile_artwork_test PRIVATE opensu::ui)
target_compile_definitions(tile_artwork_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(tile_artwork_test)
add_test(NAME tile_artwork COMMAND tile_artwork_test)

add_executable(settled_lines_test settled_lines_test.cpp)
target_link_libraries(settled_lines_test PRIVATE opensu::ui)
opensu_warnings(settled_lines_test)
add_test(NAME settled_lines COMMAND settled_lines_test)

add_executable(showcase_test showcase_test.cpp)
target_link_libraries(showcase_test PRIVATE opensu::ui)
opensu_warnings(showcase_test)
add_test(NAME showcase COMMAND showcase_test)

add_executable(wall_test wall_test.cpp)
target_link_libraries(wall_test PRIVATE opensu::ui)
opensu_warnings(wall_test)
add_test(NAME wall COMMAND wall_test)

add_executable(code_block_test code_block_test.cpp)
target_link_libraries(code_block_test PRIVATE opensu::ui)
opensu_warnings(code_block_test)
add_test(NAME code_block COMMAND code_block_test)

add_executable(split_test split_test.cpp)
target_link_libraries(split_test PRIVATE opensu::ui)
opensu_warnings(split_test)
add_test(NAME split COMMAND split_test)

add_executable(logo_backing_test logo_backing_test.cpp)
target_link_libraries(logo_backing_test PRIVATE opensu::ui)
opensu_warnings(logo_backing_test)
add_test(NAME logo_backing COMMAND logo_backing_test)

add_executable(cover_formats_test cover_formats_test.cpp)
target_link_libraries(cover_formats_test PRIVATE gpu2d::image)
opensu_warnings(cover_formats_test)
add_test(NAME cover_formats COMMAND cover_formats_test)
