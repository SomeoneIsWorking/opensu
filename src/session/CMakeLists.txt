# The session reads X11 raw keys (XInput2) and window titles, follows Gamescope's windows and sets its root properties over the
# fork's Wayland protocols, and types and points through Gamescope's input emulation (libei) on
# the stage's key map (xkbcommon).
find_package(X11 REQUIRED)
pkg_check_modules(XKBCOMMON IMPORTED_TARGET xkbcommon)
if(NOT XKBCOMMON_FOUND)
    opensu_missing_package("openSU needs libxkbcommon to type into the game in front"
        FEDORA libxkbcommon-devel DEBIAN libxkbcommon-dev)
endif()
pkg_check_modules(LIBEI IMPORTED_TARGET libei-1.0)
if(NOT LIBEI_FOUND)
    opensu_missing_package("openSU needs libei to type and point into the game"
        FEDORA libei-devel DEBIAN libei-dev)
endif()
add_library(opensu_session STATIC ei_input.cpp game_keys.cpp gamescope.cpp night_mode.cpp gamescope_windows.cpp steam_window_hiding.cpp root_properties.cpp display_sleep.cpp wayland_link.cpp window_focus.cpp window_picks.cpp window_titles.cpp monitor.cpp compositor_session.cpp restart_budget.cpp login_session.cpp stage_keymap.cpp game_stage.cpp portal_frontend.cpp x_display.cpp wayland_desktop_idle.cpp)
add_library(opensu::session ALIAS opensu_session)
opensu_add_gamescope_protocols(opensu_gamescope_protocols gamescope-windows gamescope-control)
opensu_add_wayland_client(opensu_desktop_protocols
    "${OPENSU_WAYLAND_PROTOCOLS_DIR}/staging/ext-idle-notify/ext-idle-notify-v1.xml")
target_include_directories(opensu_session PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_session
    PUBLIC opensu::display opensu::launch opensu::host opensu::input lucent::lucent
    PRIVATE opensu::fileio opensu_gamescope_protocols opensu_desktop_protocols X11::X11 X11::Xi PkgConfig::SDL3 PkgConfig::LIBEI PkgConfig::XKBCOMMON
)
target_compile_features(opensu_session PUBLIC cxx_std_20)
