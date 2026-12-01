add_executable(libretro_index_test libretro_index_test.cpp)
target_link_libraries(libretro_index_test PRIVATE paintedwall::artwork)
paintedwall_warnings(libretro_index_test)
add_test(NAME libretro_index COMMAND libretro_index_test)

add_executable(artwork_fetcher_test artwork_fetcher_test.cpp)
target_link_libraries(artwork_fetcher_test PRIVATE paintedwall::artwork lucent::lucent)
paintedwall_warnings(artwork_fetcher_test)
add_test(NAME artwork_fetcher COMMAND artwork_fetcher_test)

add_executable(game_icon_test game_icon_test.cpp)
target_link_libraries(game_icon_test PRIVATE paintedwall::artwork gpu2d::image lucent::lucent)
target_include_directories(game_icon_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_definitions(game_icon_test PRIVATE PAINTEDWALL_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
paintedwall_warnings(game_icon_test)
add_test(NAME game_icon COMMAND game_icon_test)

add_executable(apk_archive_test apk_archive_test.cpp)
target_link_libraries(apk_archive_test PRIVATE paintedwall::artwork ZLIB::ZLIB lucent::lucent
                                               Threads::Threads)
paintedwall_warnings(apk_archive_test)
add_test(NAME apk_archive COMMAND apk_archive_test)

add_executable(iisu_pack_test iisu_pack_test.cpp)
target_link_libraries(iisu_pack_test PRIVATE paintedwall::artwork ZLIB::ZLIB lucent::lucent)
target_compile_definitions(iisu_pack_test PRIVATE PAINTEDWALL_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
paintedwall_warnings(iisu_pack_test)
add_test(NAME iisu_pack COMMAND iisu_pack_test)

add_executable(steamgriddb_test steamgriddb_test.cpp)
target_link_libraries(steamgriddb_test PRIVATE paintedwall::artwork lucent::lucent nlohmann_json::nlohmann_json
    Threads::Threads)
paintedwall_warnings(steamgriddb_test)
add_test(NAME steamgriddb COMMAND steamgriddb_test)

add_executable(steamgriddb_covers_test steamgriddb_covers_test.cpp)
target_link_libraries(steamgriddb_covers_test PRIVATE paintedwall::artwork gpu2d::image lucent::lucent
                                                      nlohmann_json::nlohmann_json Threads::Threads)
target_compile_definitions(steamgriddb_covers_test PRIVATE PAINTEDWALL_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
paintedwall_warnings(steamgriddb_covers_test)
add_test(NAME steamgriddb_covers COMMAND steamgriddb_covers_test)

# Not a test: the API a hidden Painted Wall is pointed at to show SteamGridDB's covers in a frame.
add_executable(steamgriddb_api_stand_in "${CMAKE_SOURCE_DIR}/tests/support/steamgriddb_api_stand_in.cpp")
target_link_libraries(steamgriddb_api_stand_in PRIVATE gpu2d::image lucent::lucent
    nlohmann_json::nlohmann_json Threads::Threads)
paintedwall_warnings(steamgriddb_api_stand_in)

add_executable(console_theme_test console_theme_test.cpp)
target_link_libraries(console_theme_test PRIVATE paintedwall::artwork)
target_compile_definitions(console_theme_test PRIVATE PAINTEDWALL_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
paintedwall_warnings(console_theme_test)
add_test(NAME console_theme COMMAND console_theme_test)
