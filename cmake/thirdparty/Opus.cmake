# Opus, remote play's sound, for Android, whose prefix has none: the desktop's comes from the system
# or vcpkg. Static, at the release pinned. BSD-3-Clause.

set(root "${CMAKE_BINARY_DIR}/opus")
set(stage "${root}/prefix")

set(forwarded "")
foreach(variable IN ITEMS CMAKE_TOOLCHAIN_FILE ANDROID_ABI ANDROID_PLATFORM ANDROID_STL)
    if(DEFINED ${variable})
        list(APPEND forwarded "-D${variable}=${${variable}}")
    endif()
endforeach()

paintedwall_pinned_source("${root}/source"
    REPOSITORY "${PAINTEDWALL_OPUS_REPOSITORY}" COMMIT "${PAINTEDWALL_OPUS_COMMIT}")
ExternalProject_Add(paintedwall_opus
    SOURCE_DIR "${root}/source"
    BINARY_DIR "${root}/build"
    INSTALL_DIR "${stage}"
    CMAKE_ARGS
        "-DCMAKE_BUILD_TYPE=Release"
        ${forwarded}
        "-DCMAKE_INSTALL_PREFIX=${stage}"
        "-DCMAKE_INSTALL_LIBDIR=lib"
        "-DCMAKE_POSITION_INDEPENDENT_CODE=ON"
        "-DBUILD_SHARED_LIBS=OFF"
        "-DOPUS_BUILD_PROGRAMS=OFF"
        "-DOPUS_BUILD_TESTING=OFF"
    USES_TERMINAL_BUILD ON
)

file(CONFIGURE OUTPUT "${root}/PaintedWallOpusConfig.cmake" @ONLY CONTENT [=[
# Opus from Painted Wall's shared third-party prefix, at the commit Painted Wall pins.
get_filename_component(_paintedwall_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(PaintedWallOpus_COMMIT "@PAINTEDWALL_OPUS_COMMIT@")
set(PaintedWallOpus_LIBRARY "${_paintedwall_prefix}/lib/libopus.a")
set(PaintedWallOpus_INCLUDE_DIR "${_paintedwall_prefix}/include/opus")
unset(_paintedwall_prefix)
]=])
install(FILES "${stage}/lib/libopus.a" DESTINATION lib)
install(DIRECTORY "${stage}/include/opus" DESTINATION include)
install(FILES "${root}/PaintedWallOpusConfig.cmake" DESTINATION lib/cmake/PaintedWallOpus)
