# Calls from native code into the process's SDL Activity (the shell's, or the runner's in `:retro`)
# over JNI; Android's alone.
add_library(paintedwall_android STATIC activity_call.cpp)
add_library(paintedwall::android ALIAS paintedwall_android)
target_include_directories(paintedwall_android PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_android PUBLIC PkgConfig::SDL3)
target_compile_features(paintedwall_android PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_android)
