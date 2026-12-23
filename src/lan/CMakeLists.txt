# This openSU on the LAN: its paired peers, the listener they reach it on, pairing, the games each
# shares, its paired openSUs as targets of shared saves, their ROMs, installs asked of one another, and its DNS-SD announcement.
# Finding other openSUs is Avahi over the system bus on Linux, NsdManager through the shell Activity
# on Android, mDNSResponder (dns_sd.h) on macOS and dnsapi.dll's DNS-SD calls on Windows.
add_library(opensu_lan STATIC pairing_keys.cpp request_signature.cpp peer_book.cpp wire.cpp
            shared_library.cpp picture_token.cpp cover_desk.cpp remote_library.cpp peer_client.cpp host_pairing.cpp guest_pairing.cpp
            peer_save_target.cpp profile_copies.cpp login_copies.cpp netplay_asks.cpp rom_shelf.cpp rom_import.cpp install_wire.cpp
            install_shelf.cpp install_desk.cpp remote_installs.cpp lan_listener.cpp lan_node.cpp)
add_library(opensu::lan ALIAS opensu_lan)
target_include_directories(opensu_lan PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_lan
    PUBLIC opensu::library opensu::net opensu::secrets opensu::save_sync opensu::profiles opensu::fileio
           lucent::lucent nlohmann_json::nlohmann_json
    PRIVATE opensu::clock OpenSSL::Crypto)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    pkg_check_modules(LAN_LIBSYSTEMD REQUIRED IMPORTED_TARGET libsystemd)
    pkg_check_modules(LAN_FUSE REQUIRED IMPORTED_TARGET fuse3)
    target_sources(opensu_lan PRIVATE dns_sd_avahi.cpp install_drive.cpp drive_mount_fuse.cpp)
    target_link_libraries(opensu_lan PRIVATE opensu::host opensu::command PkgConfig::LAN_LIBSYSTEMD PkgConfig::LAN_FUSE)
elseif(ANDROID)
    target_sources(opensu_lan PRIVATE dns_sd_android.cpp)
    target_link_libraries(opensu_lan PRIVATE opensu::android)
elseif(APPLE)
    target_sources(opensu_lan PRIVATE dns_sd_bonjour.cpp)
    target_link_libraries(opensu_lan PRIVATE "-framework CoreFoundation"
        "-framework SystemConfiguration")
elseif(WIN32)
    # win32.hpp's UTF-8 and UTF-16 text; dnsapi.dll's DNS-SD calls are looked up when discovery
    # starts, its older DnsFree is linked.
    target_sources(opensu_lan PRIVATE dns_sd_windns.cpp)
    target_link_libraries(opensu_lan PRIVATE opensu::launch dnsapi)
else()
    message(FATAL_ERROR "openSU's LAN has no DNS-SD backend for ${CMAKE_SYSTEM_NAME}")
endif()
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(opensu_lan PRIVATE drive_mount_none.cpp)
endif()
target_compile_features(opensu_lan PUBLIC cxx_std_20)
opensu_warnings(opensu_lan)
