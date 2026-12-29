# The sandboxed Lua state on its own, which a theme's script runs in too.
add_library(opensu_lua_runtime STATIC lua_runtime.cpp)
add_library(opensu::lua_runtime ALIAS opensu_lua_runtime)
target_include_directories(opensu_lua_runtime PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_lua_runtime PUBLIC opensu::lua)
target_compile_features(opensu_lua_runtime PUBLIC cxx_std_20)
opensu_warnings(opensu_lua_runtime)

# The plugin host: the manifests, Lua plugins in sandboxed runtimes on their own threads with the
# `opensu` API and the I/O pool, and program plugins (program/), run as children.
add_library(opensu_plugin STATIC
    manifest.cpp
    permissions.cpp
    lua_json.cpp
    sources.cpp
    host_api.cpp
    io_pool.cpp
    plugin_worker.cpp
    plugin_host.cpp
    plugin_catalogue.cpp
    program/messages.cpp
    program/client.cpp
    program/programs.cpp
)
add_library(opensu::plugin ALIAS opensu_plugin)
target_include_directories(opensu_plugin PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_plugin
    PUBLIC opensu::library opensu::catalogue opensu::net opensu::lua_runtime nlohmann_json::nlohmann_json
    PRIVATE opensu::clock opensu::command lucent::lucent
)
# The names this system goes by in a plugin's manifest ("linux-x86_64"), and whether openSU can start
# a downloaded program here (docs/design/plugin-programs.md).
string(TOLOWER "${CMAKE_SYSTEM_NAME}" opensu_plugin_system)
string(REPLACE "darwin" "macos" opensu_plugin_system "${opensu_plugin_system}")
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" opensu_plugin_cpu)
string(REGEX REPLACE "^amd64$" "x86_64" opensu_plugin_cpu "${opensu_plugin_cpu}")
string(REGEX REPLACE "^aarch64$" "arm64" opensu_plugin_cpu "${opensu_plugin_cpu}")
set(opensu_runs_programs false)
if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin|Windows)$")
    set(opensu_runs_programs true)
endif()
target_compile_definitions(opensu_plugin PRIVATE
    OPENSU_PLUGIN_SYSTEM="${opensu_plugin_system}"
    OPENSU_PLUGIN_CPU="${opensu_plugin_cpu}"
    OPENSU_RUNS_PROGRAM_PLUGINS=${opensu_runs_programs})
target_compile_features(opensu_plugin PUBLIC cxx_std_20)
opensu_warnings(opensu_plugin)
