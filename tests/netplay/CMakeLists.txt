# A netplay session through its shipping code over an in-memory link.
add_executable(netplay_session_test session_test.cpp)
target_link_libraries(netplay_session_test PRIVATE paintedwall::netplay)
target_include_directories(netplay_session_test
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../ui" "${CMAKE_CURRENT_SOURCE_DIR}/..")
paintedwall_warnings(netplay_session_test)
add_test(NAME netplay_session COMMAND netplay_session_test)

add_executable(netplay_state_sync_test state_sync_test.cpp)
target_link_libraries(netplay_state_sync_test PRIVATE paintedwall::netplay paintedwall::fileio)
target_include_directories(netplay_state_sync_test
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../ui" "${CMAKE_CURRENT_SOURCE_DIR}/..")
paintedwall_warnings(netplay_state_sync_test)
add_test(NAME netplay_state_sync COMMAND netplay_state_sync_test)
