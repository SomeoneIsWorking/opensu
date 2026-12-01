# PyroWave, remote play's video codec (Vulkan compute wavelets, intra-only): the C API of the pinned
# fork, `libpyrowave-shared`, built with CMake against the part of Granite it needs (volk and the
# Vulkan headers): our fork, the commit PyroWave's own checkout script pins and macOS's sleep. Both
# are MIT. It is
# built with this prefix's own compilers: the Windows toolchain file, macOS's SDK and target, the
# NDK's ABI, API level and C++ runtime.

set(root "${CMAKE_BINARY_DIR}/pyrowave")
set(stage "${root}/prefix")
# The file the loader finds at run time, and on Windows the import library Painted Wall links.
if(WIN32)
    set(runtime "bin/libpyrowave-shared-1.dll")
    set(import_library "lib/pyrowave-shared.lib")
elseif(APPLE)
    set(runtime "lib/libpyrowave-shared.1.dylib")
    set(import_library "")
elseif(ANDROID)
    # Android's loader takes no versioned names.
    set(runtime "lib/libpyrowave-shared.so")
    set(import_library "")
else()
    set(runtime "lib/libpyrowave-shared.so.1")
    set(import_library "")
endif()

set(forwarded "")
foreach(variable IN ITEMS CMAKE_TOOLCHAIN_FILE CMAKE_OSX_ARCHITECTURES CMAKE_OSX_DEPLOYMENT_TARGET
                          CMAKE_OSX_SYSROOT ANDROID_ABI ANDROID_PLATFORM ANDROID_STL)
    if(DEFINED ${variable})
        list(APPEND forwarded "-D${variable}=${${variable}}")
    endif()
endforeach()

paintedwall_pinned_source("${root}/granite"
    REPOSITORY "${PAINTEDWALL_GRANITE_REPOSITORY}" COMMIT "${PAINTEDWALL_GRANITE_COMMIT}"
    SUBMODULES third_party/volk third_party/khronos/vulkan-headers)
paintedwall_pinned_source("${root}/source"
    REPOSITORY "${PAINTEDWALL_PYROWAVE_REPOSITORY}" COMMIT "${PAINTEDWALL_PYROWAVE_COMMIT}")
ExternalProject_Add(paintedwall_pyrowave
    SOURCE_DIR "${root}/source"
    BINARY_DIR "${root}/build"
    INSTALL_DIR "${stage}"
    CMAKE_ARGS
        "-DCMAKE_BUILD_TYPE=Release"
        "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
        "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        ${forwarded}
        "-DCMAKE_INSTALL_PREFIX=${stage}"
        "-DCMAKE_INSTALL_LIBDIR=lib"
        "-DPYROWAVE_GRANITE_DIR=${root}/granite"
        "-DPYROWAVE_TESTS=OFF"
    USES_TERMINAL_BUILD ON
)

file(CONFIGURE OUTPUT "${root}/PaintedWallPyroWaveConfig.cmake" @ONLY CONTENT [=[
# PyroWave from Painted Wall's shared third-party prefix, at the commit Painted Wall pins.
get_filename_component(_paintedwall_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(PaintedWallPyroWave_COMMIT "@PAINTEDWALL_PYROWAVE_COMMIT@")
set(PaintedWallPyroWave_LIBRARY "${_paintedwall_prefix}/@runtime@")
get_filename_component(PaintedWallPyroWave_SONAME "@runtime@" NAME)
if("@import_library@" STREQUAL "")
    set(PaintedWallPyroWave_IMPORT_LIBRARY "")
else()
    set(PaintedWallPyroWave_IMPORT_LIBRARY "${_paintedwall_prefix}/@import_library@")
endif()
set(PaintedWallPyroWave_INCLUDE_DIR "${_paintedwall_prefix}/include")
unset(_paintedwall_prefix)
]=])
# Its pkg-config file names the stage; Painted Wall reads the CMake package below.
install(DIRECTORY "${stage}/lib/" DESTINATION lib
    FILES_MATCHING PATTERN "*pyrowave-shared*" PATTERN "pkgconfig" EXCLUDE)
if(WIN32)
    install(DIRECTORY "${stage}/bin/" DESTINATION bin FILES_MATCHING PATTERN "*pyrowave-shared*")
endif()
install(DIRECTORY "${stage}/include/" DESTINATION include)
install(FILES "${root}/PaintedWallPyroWaveConfig.cmake" DESTINATION lib/cmake/PaintedWallPyroWave)
