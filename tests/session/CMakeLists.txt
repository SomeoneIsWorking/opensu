# The game-time keys test sends X11 key events.
find_package(X11 REQUIRED)
add_executable(gamescope_test gamescope_test.cpp)
target_link_libraries(gamescope_test PRIVATE paintedwall::session)
add_test(NAME gamescope COMMAND gamescope_test)

add_executable(night_mode_test night_mode_test.cpp)
target_link_libraries(night_mode_test PRIVATE paintedwall::session)
add_test(NAME night_mode COMMAND night_mode_test)

add_executable(compositor_session_test compositor_session_test.cpp)
target_link_libraries(compositor_session_test PRIVATE paintedwall::session lucent::lucent Threads::Threads)
add_test(NAME compositor_session COMMAND compositor_session_test)
set_tests_properties(compositor_session PROPERTIES TIMEOUT 120)
target_compile_definitions(compositor_session_test PRIVATE PAINTEDWALL_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")

add_executable(game_keys_test game_keys_test.cpp)
target_link_libraries(game_keys_test PRIVATE paintedwall::session X11::X11 X11::Xtst)
add_test(NAME game_keys COMMAND game_keys_test)
set_tests_properties(game_keys PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)

add_executable(login_session_test login_session_test.cpp)
target_link_libraries(login_session_test PRIVATE paintedwall::session lucent::lucent Threads::Threads)
add_test(NAME login_session COMMAND login_session_test)
set_tests_properties(login_session PROPERTIES TIMEOUT 120)
target_compile_definitions(login_session_test PRIVATE PAINTEDWALL_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")

# Not a test: tools/nested_remap's restart check runs it inside a headless KWin.
add_executable(nested_session_driver nested_session_driver.cpp)
target_link_libraries(nested_session_driver PRIVATE paintedwall::session paintedwall::config lucent::lucent)

add_executable(window_focus_test window_focus_test.cpp)
target_link_libraries(window_focus_test PRIVATE paintedwall::session)
add_test(NAME window_focus COMMAND window_focus_test)

add_executable(game_stage_test game_stage_test.cpp)
target_link_libraries(game_stage_test PRIVATE paintedwall::session)
add_test(NAME game_stage COMMAND game_stage_test)
target_compile_definitions(game_stage_test PRIVATE PAINTEDWALL_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
