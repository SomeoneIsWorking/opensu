# The Lua plugin host: sandboxed runtimes on their own threads, the `paintedwall` API, the I/O pool.
add_library(paintedwall_plugin STATIC
    manifest.cpp
    permissions.cpp
    lua_runtime.cpp
    lua_json.cpp
    sources.cpp
    host_api.cpp
    io_pool.cpp
    plugin_worker.cpp
    plugin_host.cpp
)
add_library(paintedwall::plugin ALIAS paintedwall_plugin)
target_link_libraries(paintedwall_plugin PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(paintedwall_plugin PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_plugin
    PUBLIC paintedwall::library paintedwall::net paintedwall::lua
    PRIVATE paintedwall::clock lucent::lucent
)
target_compile_features(paintedwall_plugin PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_plugin)
