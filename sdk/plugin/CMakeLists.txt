# What a program plugin is written with (docs/design/plugin-programs.md); openSU does not link it.
find_package(Threads REQUIRED)
add_library(opensu_plugin_sdk STATIC plugin.cpp)
add_library(opensu::plugin_sdk ALIAS opensu_plugin_sdk)
target_include_directories(opensu_plugin_sdk PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_plugin_sdk PUBLIC nlohmann_json::nlohmann_json Threads::Threads)
target_compile_features(opensu_plugin_sdk PUBLIC cxx_std_20)
opensu_warnings(opensu_plugin_sdk)

add_executable(example_plugin example/main.cpp)
target_link_libraries(example_plugin PRIVATE opensu::plugin_sdk)
opensu_warnings(example_plugin)
