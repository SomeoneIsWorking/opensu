# The opensu shell.
#
# Layout follows one owner per subsystem: the library model and its per-store
# sources, the controller reader, the launch handoff, the Steam client, the Gamescope
# session, host device state, and the drawn shell. Entry points compose; nothing here reaches into
# another's internals.

# What opensu-os's programs (opensu-input-method, opensu-pads) are made of comes first; in a mixed
# folder, before its opensu_shell_part().
add_subdirectory(clock)
add_subdirectory(config)
add_subdirectory(fileio)
add_subdirectory(launch)
add_subdirectory(settings)
add_subdirectory(theme)
add_subdirectory(gamepad)
add_subdirectory(input)
add_subdirectory(device)
add_subdirectory(display)
add_subdirectory(ui)
add_subdirectory(input_method)
add_subdirectory(pad_service)
opensu_shell_part()

if(ANDROID)
    add_subdirectory(android)
endif()
add_subdirectory(vdf)
add_subdirectory(secrets)
add_subdirectory(zip)
add_subdirectory(net)
add_subdirectory(content)
add_subdirectory(catalogue)
add_subdirectory(audio)
add_subdirectory(achievements)
add_subdirectory(library)
add_subdirectory(update)
add_subdirectory(artwork)
add_subdirectory(giveaways)
add_subdirectory(plugin)
add_subdirectory(steam)
# BlueZ, logind, the backlight, Gamescope, X11 and the login session are Linux's alone; host keeps
# the sums of the power limits for every system.
add_subdirectory(host)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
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
add_subdirectory(port)
add_subdirectory(svg)
add_subdirectory(touch)
add_subdirectory(tv)
add_subdirectory(app)
add_subdirectory(retro)
add_subdirectory(browser)

# On Android the shell is libmain.so, which SDL's Activity loads and enters at SDL_main.
if(ANDROID)
    add_library(opensu SHARED main.cpp android/shell_natives.cpp)
    target_link_libraries(opensu PRIVATE opensu::android)
    set_target_properties(opensu PROPERTIES OUTPUT_NAME main)
else()
    add_executable(opensu main.cpp)
endif()
target_link_libraries(opensu
    PRIVATE
        opensu::app
        opensu::ui
        opensu::pad
        opensu::launch
        opensu::steam
        opensu::library
        opensu::theme_script
        lucent::lucent
)
opensu_windowed(opensu)
# PyroWave is linked from openSU's own library directory, where it is installed.
if(TARGET opensu::pyrowave AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_property(TARGET opensu APPEND PROPERTY INSTALL_RPATH "\$ORIGIN/../${OPENSU_PYROWAVE_DIR}")
endif()
# Assets sit at share/opensu (Resources/opensu on macOS) beside the executable's directory, in the
# build tree as installed.
file(GLOB_RECURSE opensu_asset_files CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/assets/*")
# The list changes when an asset is removed, which no file's date tells.
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/assets.list" CONTENT "${opensu_asset_files}\n" @ONLY)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/assets.stamp"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf
            "$<TARGET_FILE_DIR:opensu>/../${CMAKE_INSTALL_DATADIR}/opensu"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:opensu>/../${CMAKE_INSTALL_DATADIR}/opensu"
    COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_CURRENT_BINARY_DIR}/assets.stamp"
    DEPENDS ${opensu_asset_files} "${CMAKE_CURRENT_BINARY_DIR}/assets.list")
add_custom_target(opensu_assets ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/assets.stamp")
add_dependencies(opensu opensu_assets)

install(TARGETS opensu RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(DIRECTORY "${CMAKE_SOURCE_DIR}/assets/" DESTINATION "${CMAKE_INSTALL_DATADIR}/opensu")
# Visual Studio's C++ runtime (msvcp140, vcruntime140) beside both executables: Windows ships only
# the UCRT, and a player need not have installed the redistributable. Found in the Visual Studio
# install, so a cross build from Linux (xwin) installs none.
if(MSVC AND CMAKE_HOST_WIN32)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${CMAKE_INSTALL_BINDIR}")
    include(InstallRequiredSystemLibraries)
endif()
# The desktop entry and the icon are Linux's; session mode is staged by openSU at run time.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Exec names the prefix the install goes to, known only then. The AppImage passes
    # OPENSU_DESKTOP_EXEC=opensu: whatever integrates it rewrites Exec.
    set(OPENSU_DESKTOP_EXEC "" CACHE STRING "The desktop entry's Exec (empty: <prefix>/<bindir>/opensu)")
    install(CODE "
        set(opensu_desktop_template \"${CMAKE_SOURCE_DIR}/packaging/opensu.desktop.in\")
        set(opensu_add_template \"${CMAKE_SOURCE_DIR}/packaging/opensu-add.desktop.in\")
        set(opensu_desktop_exec \"${OPENSU_DESKTOP_EXEC}\")
        set(OPENSU_DISPLAY_NAME \"${OPENSU_DISPLAY_NAME}\")
        set(opensu_desktop_bindir \"${CMAKE_INSTALL_BINDIR}\")
        set(opensu_desktop_datadir \"${CMAKE_INSTALL_DATADIR}\")
        set(opensu_desktop_stage \"${CMAKE_CURRENT_BINARY_DIR}/desktop-entry\")")
    install(SCRIPT "${CMAKE_SOURCE_DIR}/cmake/InstallDesktopEntry.cmake")
    install(FILES "${CMAKE_SOURCE_DIR}/assets/icons/opensu.svg"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
    install(FILES "${CMAKE_SOURCE_DIR}/assets/icons/opensu-gaming-mode.svg"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
endif()

# Subsystem headers are included as "library/game.hpp" and "vdf/node.hpp", so
# the source root is on the include path for every target.
target_include_directories(opensu_vdf INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_net INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_lan INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_zip INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_audio INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_library INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_giveaways INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_plugin INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_ui INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_pad INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_input INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_command INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_launch INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_steam INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu_app INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(opensu INTERFACE "${CMAKE_SOURCE_DIR}/src")

