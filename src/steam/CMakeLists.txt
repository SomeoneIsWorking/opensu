add_library(paintedwall_steam STATIC client.cpp devtools.cpp downloads.cpp download_control.cpp steam_json.cpp
    install_wizard.cpp uninstaller.cpp big_picture.cpp launch_activity.cpp orphaned_steam.cpp libraries.cpp sandbox.cpp secret_bus.cpp
    steamgriddb_sign_in.cpp steamgriddb_openid.cpp store_page.cpp)
add_library(paintedwall::steam ALIAS paintedwall_steam)
target_link_libraries(paintedwall_steam PUBLIC nlohmann_json::nlohmann_json)
# The client's modes: Painted Wall's own scoped and sandboxed Steam exist only on Linux; Android has none.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(paintedwall_steam PRIVATE client_modes_scoped.cpp)
elseif(ANDROID)
    target_sources(paintedwall_steam PRIVATE client_modes_none.cpp)
else()
    target_sources(paintedwall_steam PRIVATE client_modes_normal.cpp)
endif()
# Where a running client is found: its pid file and /proc, the Windows registry, or the process
# table's steam_osx on macOS.
if(WIN32)
    target_sources(paintedwall_steam PRIVATE desktop_steam_registry.cpp)
elseif(APPLE)
    target_sources(paintedwall_steam PRIVATE desktop_steam_process.cpp)
else()
    target_sources(paintedwall_steam PRIVATE desktop_steam_pid_file.cpp)
endif()
target_include_directories(paintedwall_steam PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_steam PUBLIC paintedwall::launch paintedwall::library paintedwall::net lucent::lucent Threads::Threads)
target_compile_features(paintedwall_steam PUBLIC cxx_std_20)
