add_library(paintedwall_vdf STATIC node.cpp parser.cpp binary.cpp)
add_library(paintedwall::vdf ALIAS paintedwall_vdf)
target_include_directories(paintedwall_vdf PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(paintedwall_vdf PUBLIC cxx_std_20)