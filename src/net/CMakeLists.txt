find_package(CURL REQUIRED)

add_library(paintedwall_net STATIC web_client.cpp kept_listings.cpp)
add_library(paintedwall::net ALIAS paintedwall_net)
target_include_directories(paintedwall_net PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_net PRIVATE CURL::libcurl lucent::lucent)
# The certificates HTTPS trusts: Android's system store there, libcurl's default elsewhere.
if(ANDROID)
    target_sources(paintedwall_net PRIVATE trust_store_android.cpp)
else()
    target_sources(paintedwall_net PRIVATE trust_store_default.cpp)
endif()
target_compile_features(paintedwall_net PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_net)
