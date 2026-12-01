# SVG files rasterised through nanosvg, for the shell's icons and the runner's touch controls.
add_library(paintedwall_svg STATIC svg_raster.cpp)
add_library(paintedwall::svg ALIAS paintedwall_svg)
target_include_directories(paintedwall_svg PUBLIC "${CMAKE_SOURCE_DIR}/src")
# gpu2d::image carries gpu2d/geometry.hpp's colour.
target_link_libraries(paintedwall_svg PUBLIC gpu2d::image PRIVATE paintedwall::nanosvg)
target_compile_features(paintedwall_svg PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_svg)

# The macOS package's app icon, rendered from assets/icons/paintedwall.svg by tools/package/macos.
if(APPLE)
    add_executable(paintedwall-svg-png svg_png.cpp)
    target_link_libraries(paintedwall-svg-png PRIVATE paintedwall::svg lucent::lucent)
    paintedwall_warnings(paintedwall-svg-png)
endif()
