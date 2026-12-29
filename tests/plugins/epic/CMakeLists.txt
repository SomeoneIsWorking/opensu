add_executable(epic_plugin_test epic_test.cpp)
target_link_libraries(epic_plugin_test PRIVATE opensu::epic opensu::command lucent::lucent ZLIB::ZLIB OpenSSL::Crypto)
target_include_directories(epic_plugin_test PRIVATE "${CMAKE_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/src")
target_compile_definitions(epic_plugin_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
opensu_warnings(epic_plugin_test)
add_test(NAME epic_plugin COMMAND epic_plugin_test)

# The plugin with a made-up Epic, for tests/app and tools/plugin_run.
add_executable(epic_stand_in stand_in.cpp)
set_target_properties(epic_stand_in PROPERTIES OUTPUT_NAME epic-stand-in)
target_link_libraries(epic_stand_in PRIVATE opensu::epic lucent::lucent ZLIB::ZLIB OpenSSL::Crypto)
target_include_directories(epic_stand_in PRIVATE "${CMAKE_SOURCE_DIR}")
opensu_warnings(epic_stand_in)
opensu_epic_folder(epic_stand_in "${CMAKE_CURRENT_BINARY_DIR}/epic")
