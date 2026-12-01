add_executable(desktop_steam_test desktop_steam_test.cpp)
target_link_libraries(desktop_steam_test PRIVATE paintedwall::steam)
add_test(NAME desktop_steam COMMAND desktop_steam_test)

add_executable(steam_client_test client_test.cpp)
target_link_libraries(steam_client_test PRIVATE paintedwall::steam lucent::lucent Threads::Threads)
add_test(NAME steam_client COMMAND steam_client_test)
set_tests_properties(steam_client PROPERTIES TIMEOUT 180)

foreach(test desktop_steam_test steam_client_test)
    target_compile_definitions(${test} PRIVATE PAINTEDWALL_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
endforeach()

add_executable(steam_devtools_test devtools_test.cpp)
target_link_libraries(steam_devtools_test PRIVATE paintedwall::steam lucent::lucent Threads::Threads)
add_test(NAME steam_devtools COMMAND steam_devtools_test)

add_executable(steamgriddb_sign_in_test steamgriddb_sign_in_test.cpp)
target_link_libraries(steamgriddb_sign_in_test PRIVATE paintedwall::steam lucent::lucent Threads::Threads)
add_test(NAME steamgriddb_sign_in COMMAND steamgriddb_sign_in_test)
add_executable(steamgriddb_openid_test steamgriddb_openid_test.cpp)
target_link_libraries(steamgriddb_openid_test PRIVATE paintedwall::steam lucent::lucent)
add_test(NAME steamgriddb_openid COMMAND steamgriddb_openid_test)
