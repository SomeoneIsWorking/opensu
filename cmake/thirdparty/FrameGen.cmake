# framegen (MIT), the frame pacer and Lossless generator, from the Gamescope fork's `framegen/` at the
# commit Painted Wall pins for Gamescope, so the guest and the host's Gamescope run one revision of it.
# Only the SPIR-V headers submodule is fetched; a static library with its headers, built with this
# prefix's compilers or the NDK's ABI, API level and C++ runtime.

set(root "${CMAKE_BINARY_DIR}/framegen")
set(stage "${root}/prefix")

set(forwarded "")
foreach(variable IN ITEMS CMAKE_C_COMPILER CMAKE_CXX_COMPILER CMAKE_TOOLCHAIN_FILE ANDROID_ABI
        ANDROID_PLATFORM ANDROID_STL)
    if(DEFINED ${variable})
        list(APPEND forwarded "-D${variable}=${${variable}}")
    endif()
endforeach()

paintedwall_pinned_source("${root}/source"
    REPOSITORY "${PAINTEDWALL_GAMESCOPE_REPOSITORY}"
    COMMIT "${PAINTEDWALL_GAMESCOPE_COMMIT}"
    SUBMODULES thirdparty/SPIRV-Headers)
ExternalProject_Add(paintedwall_framegen
    SOURCE_DIR "${root}/source"
    SOURCE_SUBDIR framegen
    BINARY_DIR "${root}/build"
    INSTALL_DIR "${stage}"
    CMAKE_ARGS
        "-DCMAKE_BUILD_TYPE=Release"
        ${forwarded}
        "-DCMAKE_INSTALL_PREFIX=${stage}"
        "-DCMAKE_INSTALL_LIBDIR=lib"
    USES_TERMINAL_BUILD ON
)

file(CONFIGURE OUTPUT "${root}/PaintedWallFrameGenConfig.cmake" @ONLY CONTENT [=[
# framegen from Painted Wall's shared third-party prefix, at the Gamescope commit Painted Wall pins.
set(PaintedWallFrameGen_COMMIT "@PAINTEDWALL_GAMESCOPE_COMMIT@")
include("${CMAKE_CURRENT_LIST_DIR}/../framegen/framegenConfig.cmake")
]=])
install(DIRECTORY "${stage}/lib/" DESTINATION lib)
install(DIRECTORY "${stage}/include/framegen" DESTINATION include)
install(DIRECTORY "${stage}/share/licenses/framegen" DESTINATION share/licenses)
install(FILES "${root}/PaintedWallFrameGenConfig.cmake" DESTINATION lib/cmake/PaintedWallFrameGen)
