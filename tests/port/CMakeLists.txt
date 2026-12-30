add_executable(port_link_test port_link_test.cpp)
target_link_libraries(port_link_test PRIVATE opensu::port opensu::command nlohmann_json::nlohmann_json)
target_include_directories(port_link_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
opensu_warnings(port_link_test)
add_dependencies(port_link_test example_port)
target_compile_definitions(port_link_test PRIVATE
    OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch"
    OPENSU_EXAMPLE_PORT="$<TARGET_FILE:example_port>")
add_test(NAME port_link COMMAND port_link_test)

add_executable(mod_rules_test mod_rules_test.cpp)
target_link_libraries(mod_rules_test PRIVATE opensu::port nlohmann_json::nlohmann_json)
target_include_directories(mod_rules_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
opensu_warnings(mod_rules_test)
target_compile_definitions(mod_rules_test PRIVATE
    OPENSU_EXAMPLE_MODS="${PROJECT_SOURCE_DIR}/sdk/port/example/mods.json")
add_test(NAME mod_rules COMMAND mod_rules_test)
