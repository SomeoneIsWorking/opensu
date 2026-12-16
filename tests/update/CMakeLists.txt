add_executable(self_update_test self_update_test.cpp)
target_link_libraries(self_update_test PRIVATE opensu::update opensu::library opensu::net lucent::lucent
    nlohmann_json::nlohmann_json)
target_include_directories(self_update_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_compile_definitions(self_update_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(self_update_test)
add_test(NAME self_update COMMAND self_update_test)
