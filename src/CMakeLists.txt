# The paintedwall shell.
#
# Layout follows one owner per subsystem: the library model and its per-store
# sources, the controller reader, the launch handoff, the Steam client, the Gamescope
# session, host device state, and the drawn shell. Entry points compose; nothing here reaches into
# another's internals.

if(ANDROID)
    add_subdirectory(android)
endif()
add_subdirectory(vdf)
add_subdirectory(clock)
add_subdirectory(config)
add_subdirectory(fileio)
add_subdirectory(secrets)
add_subdirectory(zip)
add_subdirectory(settings)
add_subdirectory(net)
add_subdirectory(audio)
add_subdirectory(theme)
add_subdirectory(library)
add_subdirectory(artwork)
add_subdirectory(giveaways)
add_subdirectory(plugin)
add_subdirectory(gamepad)
add_subdirectory(input)
add_subdirectory(launch)
add_subdirectory(steam)
add_subdirectory(display)
# BlueZ, logind, the backlight, Gamescope, X11 and the login session are Linux's alone.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_subdirectory(host)
    add_subdirectory(session)
endif()
add_subdirectory(save_sync)
add_subdirectory(profiles)
add_subdirectory(lan)
add_subdirectory(stream)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR ANDROID)
    add_subdirectory(frame_gen)
endif()
add_subdirectory(netplay)
add_subdirectory(online)
add_subdirectory(device)
add_subdirectory(svg)
add_subdirectory(touch)
add_subdirectory(ui)
add_subdirectory(app)
add_subdirectory(retro)
add_subdirectory(browser)

# On Android the shell is libmain.so, which SDL's Activity loads and enters at SDL_main.
if(ANDROID)
    add_library(paintedwall SHARED main.cpp)
    set_target_properties(paintedwall PROPERTIES OUTPUT_NAME main)
else()
    add_executable(paintedwall main.cpp)
endif()
target_link_libraries(paintedwall
    PRIVATE
        paintedwall::app
        paintedwall::ui
        paintedwall::pad
        paintedwall::launch
        paintedwall::steam
        paintedwall::library
        lucent::lucent
)
paintedwall_windowed(paintedwall)
# PyroWave is linked from Painted Wall's own library directory, where it is installed.
if(TARGET paintedwall::pyrowave AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_property(TARGET paintedwall APPEND PROPERTY INSTALL_RPATH "\$ORIGIN/../${PAINTEDWALL_PYROWAVE_DIR}")
endif()
# Assets sit at share/paintedwall (Resources/paintedwall on macOS) beside the executable's directory, in the
# build tree as installed.
file(GLOB_RECURSE paintedwall_asset_files CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/assets/*")
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/assets.stamp"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:paintedwall>/../${CMAKE_INSTALL_DATADIR}/paintedwall"
    COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_CURRENT_BINARY_DIR}/assets.stamp"
    DEPENDS ${paintedwall_asset_files})
add_custom_target(paintedwall_assets ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/assets.stamp")
add_dependencies(paintedwall paintedwall_assets)

install(TARGETS paintedwall RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(DIRECTORY "${CMAKE_SOURCE_DIR}/assets/" DESTINATION "${CMAKE_INSTALL_DATADIR}/paintedwall")
# Visual Studio's C++ runtime (msvcp140, vcruntime140) beside both executables: Windows ships only
# the UCRT, and a player need not have installed the redistributable. Found in the Visual Studio
# install, so a cross build from Linux (xwin) installs none.
if(MSVC AND CMAKE_HOST_WIN32)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${CMAKE_INSTALL_BINDIR}")
    include(InstallRequiredSystemLibraries)
endif()
# The desktop entry and the icon are Linux's; session mode is staged by Painted Wall at run time.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Exec names the prefix the install goes to, known only then. The AppImage passes
    # PAINTEDWALL_DESKTOP_EXEC=paintedwall: whatever integrates it rewrites Exec.
    set(PAINTEDWALL_DESKTOP_EXEC "" CACHE STRING "The desktop entry's Exec (empty: <prefix>/<bindir>/paintedwall)")
    install(CODE "
        set(paintedwall_desktop_template \"${CMAKE_SOURCE_DIR}/packaging/paintedwall.desktop.in\")
        set(paintedwall_desktop_exec \"${PAINTEDWALL_DESKTOP_EXEC}\")
        set(paintedwall_desktop_bindir \"${CMAKE_INSTALL_BINDIR}\")
        set(paintedwall_desktop_datadir \"${CMAKE_INSTALL_DATADIR}\")
        set(paintedwall_desktop_stage \"${CMAKE_CURRENT_BINARY_DIR}/desktop-entry\")")
    install(SCRIPT "${CMAKE_SOURCE_DIR}/cmake/InstallDesktopEntry.cmake")
    install(FILES "${CMAKE_SOURCE_DIR}/assets/icons/paintedwall.svg"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
endif()

# Subsystem headers are included as "library/game.hpp" and "vdf/node.hpp", so
# the source root is on the include path for every target.
target_include_directories(paintedwall_vdf INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_net INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_lan INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_zip INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_audio INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_audio_model INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_library INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_giveaways INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_plugin INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_ui INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_pad INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_input INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_command INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_launch INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_steam INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall_app INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(paintedwall INTERFACE "${CMAKE_SOURCE_DIR}/src")

