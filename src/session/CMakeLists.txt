# The session reads X11 input, follows Gamescope's windows and sets its root properties over the
# fork's Wayland protocols, and types and points through Gamescope's input emulation (libei) on
# the stage's key map (xkbcommon).
find_package(X11 REQUIRED)
if(NOT X11_Xfixes_FOUND)
    paintedwall_missing_package("Painted Wall needs libXfixes to take touches at the screen's edge over a game"
        FEDORA libXfixes-devel DEBIAN libxfixes-dev)
endif()
pkg_check_modules(XKBCOMMON IMPORTED_TARGET xkbcommon)
if(NOT XKBCOMMON_FOUND)
    paintedwall_missing_package("Painted Wall needs libxkbcommon to type into the game in front"
        FEDORA libxkbcommon-devel DEBIAN libxkbcommon-dev)
endif()
pkg_check_modules(LIBEI IMPORTED_TARGET libei-1.0)
if(NOT LIBEI_FOUND)
    paintedwall_missing_package("Painted Wall needs libei to type and point into the game"
        FEDORA libei-devel DEBIAN libei-dev)
endif()
add_library(paintedwall_session STATIC ei_input.cpp game_keys.cpp gamescope.cpp night_mode.cpp gamescope_windows.cpp steam_window_hiding.cpp root_properties.cpp stage_wayland.cpp window_focus.cpp monitor.cpp compositor_session.cpp restart_budget.cpp login_session.cpp stage_keymap.cpp game_stage.cpp x_display.cpp)
add_library(paintedwall::session ALIAS paintedwall_session)
paintedwall_add_gamescope_protocols(paintedwall_gamescope_protocols gamescope-windows)
target_include_directories(paintedwall_session PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_session
    PUBLIC paintedwall::display paintedwall::launch paintedwall::host paintedwall::input lucent::lucent
    PRIVATE paintedwall::fileio paintedwall_gamescope_protocols X11::X11 X11::Xfixes X11::Xi PkgConfig::SDL3 PkgConfig::LIBEI PkgConfig::XKBCOMMON
)
target_compile_features(paintedwall_session PUBLIC cxx_std_20)
