add_executable(panel_frames_test panel_frames_test.cpp)
target_include_directories(panel_frames_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
opensu_warnings(panel_frames_test)
add_test(NAME panel_frames COMMAND panel_frames_test)
