# The TV on the network as the Android TV remote service drives it.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

find_package(OpenSSL 3.0 REQUIRED COMPONENTS SSL Crypto)
add_library(opensu_tv STATIC remote_wire.cpp tls_link.cpp android_tv.cpp network_television.cpp)
add_library(opensu::tv ALIAS opensu_tv)
target_include_directories(opensu_tv PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(opensu_tv PUBLIC opensu::command PRIVATE lucent::lucent nlohmann_json::nlohmann_json OpenSSL::SSL OpenSSL::Crypto)
target_compile_features(opensu_tv PUBLIC cxx_std_20)
opensu_warnings(opensu_tv)
