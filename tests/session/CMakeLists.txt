# The game-time keys test sends X11 key events; the window titles test sets window properties.
find_package(X11 REQUIRED)
add_executable(gamescope_test gamescope_test.cpp)
target_link_libraries(gamescope_test PRIVATE opensu::session)
add_test(NAME gamescope COMMAND gamescope_test)

add_executable(portal_frontend_test portal_frontend_test.cpp)
target_link_libraries(portal_frontend_test PRIVATE opensu::session)
target_compile_definitions(portal_frontend_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME portal_frontend COMMAND portal_frontend_test)

add_executable(night_mode_test night_mode_test.cpp)
target_link_libraries(night_mode_test PRIVATE opensu::session)
add_test(NAME night_mode COMMAND night_mode_test)

add_executable(compositor_session_test compositor_session_test.cpp)
target_link_libraries(compositor_session_test PRIVATE opensu::session lucent::lucent Threads::Threads)
add_test(NAME compositor_session COMMAND compositor_session_test)
set_tests_properties(compositor_session PROPERTIES TIMEOUT 120)
target_compile_definitions(compositor_session_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")

add_executable(game_keys_test game_keys_test.cpp)
if(NOT X11_Xtst_FOUND)
    opensu_missing_package("game_keys_test needs libXtst to press keys on its X server"
        FEDORA libXtst-devel DEBIAN libxtst-dev)
endif()
target_link_libraries(game_keys_test PRIVATE opensu::session X11::X11 X11::Xtst)
add_test(NAME game_keys COMMAND game_keys_test)
set_tests_properties(game_keys PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)

add_executable(login_session_test login_session_test.cpp)
target_link_libraries(login_session_test PRIVATE opensu::session lucent::lucent Threads::Threads)
add_test(NAME login_session COMMAND login_session_test)
set_tests_properties(login_session PROPERTIES TIMEOUT 120)
target_compile_definitions(login_session_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")

add_executable(window_focus_test window_focus_test.cpp)
target_link_libraries(window_focus_test PRIVATE opensu::session)
add_test(NAME window_focus COMMAND window_focus_test)

add_executable(window_picks_test window_picks_test.cpp)
target_link_libraries(window_picks_test PRIVATE opensu::session)
add_test(NAME window_picks COMMAND window_picks_test)

add_executable(window_titles_test window_titles_test.cpp)
target_link_libraries(window_titles_test PRIVATE opensu::session X11::X11)
add_test(NAME window_titles COMMAND window_titles_test)
set_tests_properties(window_titles PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)

add_executable(game_stage_test game_stage_test.cpp)
target_link_libraries(game_stage_test PRIVATE opensu::session)
add_test(NAME game_stage COMMAND game_stage_test)
target_compile_definitions(game_stage_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")

# A stage that restarts, its Gamescope a fake that serves Wayland (libwayland-server) and input
# emulation (libeis).
pkg_check_modules(WAYLAND_SERVER IMPORTED_TARGET wayland-server)
pkg_check_modules(LIBEIS IMPORTED_TARGET libeis-1.0)
if(NOT WAYLAND_SERVER_FOUND OR NOT LIBEIS_FOUND)
    opensu_missing_package("stage_return_test needs libwayland-server and libeis to stand in for Gamescope"
        FEDORA wayland-devel libei-devel DEBIAN libwayland-dev libeis-dev)
endif()
add_executable(stage_return_test stage_return_test.cpp fake_gamescope.cpp)
target_link_libraries(stage_return_test PRIVATE opensu::app opensu::session opensu::launch opensu_gamescope_protocols
    PkgConfig::WAYLAND_SERVER PkgConfig::LIBEIS lucent::lucent Threads::Threads)
add_test(NAME stage_return COMMAND stage_return_test)
set_tests_properties(stage_return PROPERTIES TIMEOUT 120)
target_compile_definitions(stage_return_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
