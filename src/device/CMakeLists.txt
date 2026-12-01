# Host device state the shell shows: the system battery, the controllers' batteries and the real
# Wii Remotes, read from the kernel's HID devices on Linux; a handheld's stick ring lights.
add_library(paintedwall_device STATIC battery.cpp controller_batteries_sysfs.cpp handheld.cpp
    ring_lights.cpp)
add_library(paintedwall::device ALIAS paintedwall_device)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(paintedwall_device PRIVATE wii_remotes_sysfs.cpp)
else()
    target_sources(paintedwall_device PRIVATE wii_remotes_none.cpp)
endif()
target_include_directories(paintedwall_device PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(paintedwall_device PUBLIC PkgConfig::SDL3)
target_compile_features(paintedwall_device PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_device)
