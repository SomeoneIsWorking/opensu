add_library(paintedwall_command STATIC command.cpp)
add_library(paintedwall::command ALIAS paintedwall_command)
# A short-lived child: posix_spawn in a process group, or CreateProcessW in a Job Object. Its pipes
# close on exec through pipe2, which macOS lacks.
if(WIN32)
    target_sources(paintedwall_command PRIVATE win32_child.cpp win32.cpp)
else()
    target_sources(paintedwall_command PRIVATE posix_child.cpp child_environment.cpp)
    if(APPLE)
        target_sources(paintedwall_command PRIVATE child_pipe_darwin.cpp)
    else()
        target_sources(paintedwall_command PRIVATE child_pipe_linux.cpp)
    endif()
endif()
target_include_directories(paintedwall_command PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_command PUBLIC lucent::lucent)
target_compile_features(paintedwall_command PUBLIC cxx_std_20)

add_library(paintedwall_launch STATIC handoff.cpp launch_progress.cpp process_tree.cpp emulator_running.cpp
    orphaned_scopes.cpp)
add_library(paintedwall::launch ALIAS paintedwall_launch)
# The process table: /proc on Linux, Toolhelp32 on Windows, libproc and sysctl on macOS; Android
# has none, so no game is found by its hint there.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(paintedwall_launch PRIVATE process_table_proc.cpp)
elseif(WIN32)
    target_sources(paintedwall_launch PRIVATE process_table_toolhelp.cpp)
    target_link_libraries(paintedwall_launch PRIVATE shell32)
elseif(APPLE)
    target_sources(paintedwall_launch PRIVATE process_table_darwin.cpp)
else()
    target_sources(paintedwall_launch PRIVATE process_table_none.cpp)
endif()
# One process's /proc entries, which only Linux has.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(paintedwall_launch PRIVATE procfs_linux.cpp)
else()
    target_sources(paintedwall_launch PRIVATE procfs_none.cpp)
endif()
# How a Steam game is handed to the client: `steam -applaunch`, or the steam:// link through the
# Windows shell or macOS's `open`.
if(WIN32)
    target_sources(paintedwall_launch PRIVATE steam_request_url.cpp)
elseif(APPLE)
    target_sources(paintedwall_launch PRIVATE steam_request_open.cpp)
else()
    target_sources(paintedwall_launch PRIVATE steam_request_applaunch.cpp)
endif()
# The launcher's backend: on Linux the one its Containment picks at run time (a systemd user scope, else a keeper process), a Job Object on Windows and a process
# group on macOS (the desktop's windows for the handoff on both), an intent from the shell's
# Activity on Android.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(paintedwall_launch PRIVATE process_launcher_linux.cpp process_launcher_systemd_scope.cpp
        process_launcher_keeper.cpp containment_linux.cpp)
elseif(WIN32)
    target_sources(paintedwall_launch PRIVATE process_launcher_job_object.cpp win32_windows.cpp)
elseif(ANDROID)
    target_sources(paintedwall_launch PRIVATE process_launcher_intent.cpp)
    target_link_libraries(paintedwall_launch PRIVATE paintedwall::android)
elseif(APPLE)
    target_sources(paintedwall_launch PRIVATE process_launcher_process_group.cpp quartz_windows.cpp)
    target_link_libraries(paintedwall_launch PRIVATE "-framework CoreGraphics"
        "-framework CoreFoundation")
endif()
# Which containment launches use, decided once per process: probed on Linux, the platform's
# own group elsewhere.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(paintedwall_launch PRIVATE containment_platform.cpp)
endif()
# What a launch can start: an executable file, except on Android, where the intent decides.
if(NOT ANDROID)
    target_sources(paintedwall_launch PRIVATE process_launcher_executable.cpp)
endif()
target_include_directories(paintedwall_launch PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_launch PUBLIC paintedwall::command paintedwall::library lucent::lucent)
target_compile_features(paintedwall_launch PUBLIC cxx_std_20)
