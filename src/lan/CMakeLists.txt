# This Painted Wall on the LAN: its paired peers, the listener they reach it on, pairing, the games each
# shares, its paired Painted Walls as targets of shared saves, their ROMs, and its DNS-SD announcement.
# Finding other Painted Walls is Avahi over the system bus on Linux, NsdManager through the shell Activity
# on Android, mDNSResponder (dns_sd.h) on macOS and dnsapi.dll's DNS-SD calls on Windows.
add_library(paintedwall_lan STATIC pairing_keys.cpp request_signature.cpp peer_book.cpp wire.cpp
            shared_library.cpp cover_desk.cpp remote_library.cpp peer_client.cpp host_pairing.cpp guest_pairing.cpp
            peer_save_target.cpp profile_copies.cpp login_copies.cpp netplay_asks.cpp rom_shelf.cpp rom_import.cpp lan_listener.cpp
            lan_node.cpp)
add_library(paintedwall::lan ALIAS paintedwall_lan)
target_include_directories(paintedwall_lan PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_lan
    PUBLIC paintedwall::library paintedwall::net paintedwall::secrets paintedwall::save_sync paintedwall::profiles lucent::lucent
           nlohmann_json::nlohmann_json
    PRIVATE paintedwall::clock paintedwall::fileio OpenSSL::Crypto)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    pkg_check_modules(LAN_LIBSYSTEMD REQUIRED IMPORTED_TARGET libsystemd)
    target_sources(paintedwall_lan PRIVATE dns_sd_avahi.cpp)
    target_link_libraries(paintedwall_lan PRIVATE paintedwall::host PkgConfig::LAN_LIBSYSTEMD)
elseif(ANDROID)
    target_sources(paintedwall_lan PRIVATE dns_sd_android.cpp)
    target_link_libraries(paintedwall_lan PRIVATE paintedwall::android)
elseif(APPLE)
    target_sources(paintedwall_lan PRIVATE dns_sd_bonjour.cpp)
    target_link_libraries(paintedwall_lan PRIVATE "-framework CoreFoundation"
        "-framework SystemConfiguration")
elseif(WIN32)
    # win32.hpp's UTF-8 and UTF-16 text; dnsapi.dll's DNS-SD calls are looked up when discovery
    # starts, its older DnsFree is linked.
    target_sources(paintedwall_lan PRIVATE dns_sd_windns.cpp)
    target_link_libraries(paintedwall_lan PRIVATE paintedwall::launch dnsapi)
else()
    message(FATAL_ERROR "Painted Wall's LAN has no DNS-SD backend for ${CMAKE_SYSTEM_NAME}")
endif()
target_compile_features(paintedwall_lan PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_lan)
