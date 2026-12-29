# What a fan port shows openSU its options and quick saves with (docs/design/port-sdk.md); openSU does
# not link it.
find_package(Threads REQUIRED)
add_library(opensu_port_sdk STATIC port.cpp)
add_library(opensu::port_sdk ALIAS opensu_port_sdk)
target_include_directories(opensu_port_sdk PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_port_sdk PRIVATE nlohmann_json::nlohmann_json Threads::Threads)
target_compile_features(opensu_port_sdk PUBLIC cxx_std_20)
opensu_warnings(opensu_port_sdk)

add_executable(example_port example/main.cpp)
target_link_libraries(example_port PRIVATE
    opensu::port_sdk nlohmann_json::nlohmann_json PkgConfig::SDL3)
opensu_warnings(example_port)
