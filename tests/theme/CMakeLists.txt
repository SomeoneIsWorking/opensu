add_executable(interface_theme_test interface_theme_test.cpp)
target_link_libraries(interface_theme_test PRIVATE opensu::theme_script)
target_compile_definitions(interface_theme_test PRIVATE
    OPENSU_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets"
    OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(interface_theme_test)
add_test(NAME interface_theme COMMAND interface_theme_test)

add_executable(theme_script_test theme_script_test.cpp)
target_link_libraries(theme_script_test PRIVATE opensu::theme_script)
target_compile_definitions(theme_script_test PRIVATE
    OPENSU_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets"
    OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(theme_script_test)
add_test(NAME theme_script COMMAND theme_script_test)

add_executable(theme_catalogue_test theme_catalogue_test.cpp)
target_link_libraries(theme_catalogue_test PRIVATE opensu::theme_catalogue opensu::launch lucent::lucent
    nlohmann_json::nlohmann_json)
target_include_directories(theme_catalogue_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_definitions(theme_catalogue_test PRIVATE
    OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(theme_catalogue_test)
add_test(NAME theme_catalogue COMMAND theme_catalogue_test)
