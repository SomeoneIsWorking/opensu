find_package(CURL REQUIRED)

add_library(opensu_net STATIC web_client.cpp kept_listings.cpp)
add_library(opensu::net ALIAS opensu_net)
target_include_directories(opensu_net PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_net PRIVATE CURL::libcurl opensu::clock lucent::lucent)
# The certificates HTTPS trusts: Android's system store there, libcurl's default elsewhere.
if(ANDROID)
    target_sources(opensu_net PRIVATE trust_store_android.cpp)
else()
    target_sources(opensu_net PRIVATE trust_store_default.cpp)
endif()
target_compile_features(opensu_net PUBLIC cxx_std_20)
opensu_warnings(opensu_net)

# The signed files openSU's repositories publish.
add_library(opensu_signed_feed STATIC signed_feed.cpp)
add_library(opensu::signed_feed ALIAS opensu_signed_feed)
target_include_directories(opensu_signed_feed PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(opensu_signed_feed PUBLIC opensu::net
    PRIVATE opensu::fileio lucent::lucent nlohmann_json::nlohmann_json OpenSSL::Crypto)
target_compile_features(opensu_signed_feed PUBLIC cxx_std_20)
opensu_warnings(opensu_signed_feed)
