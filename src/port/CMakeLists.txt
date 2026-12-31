# openSU's side of a fan port with the SDK (sdk/port): the lines it tells, and the socket it connects
# to (docs/design/port-sdk.md).
add_library(opensu_port STATIC messages.cpp mod_rules.cpp mod_shelf.cpp mod_sites.cpp)
add_library(opensu::port ALIAS opensu_port)
if(WIN32 OR ANDROID)
    target_sources(opensu_port PRIVATE port_link_none.cpp)
else()
    target_sources(opensu_port PRIVATE port_link_posix.cpp)
endif()
target_include_directories(opensu_port PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(opensu_port PUBLIC nlohmann_json::nlohmann_json PRIVATE opensu::fileio opensu::net opensu::zip lucent::lucent Threads::Threads)
target_compile_features(opensu_port PUBLIC cxx_std_20)
opensu_warnings(opensu_port)
