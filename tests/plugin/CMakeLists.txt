add_executable(plugin_host_test plugin_host_test.cpp)
target_link_libraries(plugin_host_test PRIVATE opensu::plugin)
target_include_directories(plugin_host_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
opensu_warnings(plugin_host_test)
target_compile_definitions(plugin_host_test PRIVATE OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch")
add_test(NAME plugin_host COMMAND plugin_host_test)

add_executable(eden_playtime_test eden_playtime_test.cpp)
target_link_libraries(eden_playtime_test PRIVATE opensu::plugin)
target_include_directories(eden_playtime_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
opensu_warnings(eden_playtime_test)
target_compile_definitions(eden_playtime_test PRIVATE
    OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch"
    OPENSU_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets")
add_test(NAME eden_playtime COMMAND eden_playtime_test)

add_executable(manifest_test manifest_test.cpp)
target_link_libraries(manifest_test PRIVATE opensu::plugin)
target_include_directories(manifest_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
opensu_warnings(manifest_test)
add_test(NAME plugin_manifest COMMAND manifest_test)

# The example plugin's folder, and the one that breaks the contract where there is a Python for it.
if(TARGET example_plugin)
    add_executable(program_test program_test.cpp)
    target_link_libraries(program_test PRIVATE opensu::plugin)
    target_include_directories(program_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
    opensu_warnings(program_test)
    add_dependencies(program_test example_plugin example_game)
    target_compile_definitions(program_test PRIVATE
        OPENSU_TEST_SCRATCH="${CMAKE_BINARY_DIR}/test-scratch"
        OPENSU_EXAMPLE_PLUGIN="$<TARGET_FILE_DIR:example_plugin>")
    find_package(Python3 COMPONENTS Interpreter)
    # The faulty plugin locks files as POSIX does.
    if(Python3_Interpreter_FOUND AND NOT WIN32)
        target_compile_definitions(program_test PRIVATE
            OPENSU_PYTHON="${Python3_EXECUTABLE}"
            OPENSU_FAULTY_PLUGIN="${CMAKE_SOURCE_DIR}/tools/plugin_check/tests/faulty_plugin.py")
    endif()
    add_test(NAME program_plugins COMMAND program_test)
    set_tests_properties(program_plugins PROPERTIES TIMEOUT 120)
endif()
