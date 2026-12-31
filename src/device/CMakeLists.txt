# Host device state the shell shows: the system battery and when it changes, the controllers' batteries and the real
# Wii Remotes, read from the kernel's HID devices on Linux; Wi-Fi's signal; a handheld's stick ring
# lights; Xbox wireless adapters and their controllers through xone.
add_library(opensu_device STATIC battery.cpp controller_batteries_sysfs.cpp handheld.cpp
    power_events_common.cpp ring_lights.cpp xbox_dongles.cpp)
add_library(opensu::device ALIAS opensu_device)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(opensu_device PRIVATE charger_sysfs.cpp wii_remotes_sysfs.cpp wifi_sysfs.cpp xbox_dongles_sysfs.cpp
        power_events_netlink.cpp)
else()
    target_sources(opensu_device PRIVATE charger_none.cpp wii_remotes_none.cpp wifi_none.cpp xbox_dongles_none.cpp
        power_events_none.cpp)
endif()
target_include_directories(opensu_device PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(opensu_device PUBLIC PkgConfig::SDL3)
target_compile_features(opensu_device PUBLIC cxx_std_20)
opensu_warnings(opensu_device)
