add_executable(observable_test observable_test.cpp)
target_include_directories(observable_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
opensu_warnings(observable_test)
add_test(NAME observable COMMAND observable_test)
