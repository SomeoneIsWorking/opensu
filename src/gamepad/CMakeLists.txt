# Controllers: the shell's controls, the pads, and key repeat. The pads come from this OS's
# `PadSource`: evdev on Linux, with uinput virtual pads a game reads while they are held; SDL's
# gamepads elsewhere. The SDL backend is portable, so it is compiled on Linux too.
add_library(opensu_pad STATIC
    event.cpp chord_gate.cpp forward_map.cpp motion_turn.cpp direction_repeat.cpp sdl_pads.cpp sdl_guid.cpp
    wii_pointer_range.cpp hall_correction.cpp pad_calibration.cpp trigger_pulls.cpp gyro_rest.cpp pad_order.cpp calibration_log.cpp stick_reach.cpp)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(opensu_pad PRIVATE pad_translator.cpp evdev_device.cpp foreign_pads.cpp uinput_write.cpp virtual_pad.cpp dualshock4_report.cpp xbox_report.cpp uhid_device.cpp virtual_keyboard.cpp evdev_pads.cpp pad_listing.cpp kept_pad_folder.cpp rumble_gain.cpp pad_rumble.cpp
        pad_source_evdev.cpp remote_pad.cpp joycon_layout.cpp wii_remote_layout.cpp wii_slot.cpp
        pad_service_lock.cpp pad_handover.cpp)
else()
    target_sources(opensu_pad PRIVATE pad_source_sdl.cpp)
endif()
add_library(opensu::pad ALIAS opensu_pad)
target_include_directories(opensu_pad PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_pad PUBLIC PkgConfig::SDL3 opensu::device PRIVATE opensu::clock lucent::lucent)
target_compile_features(opensu_pad PUBLIC cxx_std_20)
opensu_warnings(opensu_pad)
