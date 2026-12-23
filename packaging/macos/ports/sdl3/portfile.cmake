# openSU's SDL fork in place of vcpkg's SDL3: its GPU API wraps an IOSurface plane as a Metal
# texture, so remote play draws the video decoder's picture where it lies. pin.cmake holds the
# fork's line of cmake/ThirdParty.cmake (tools/check/macos.py writes it), so a new pin is a new port
# to vcpkg's binary cache.
include("${CMAKE_CURRENT_LIST_DIR}/pin.cmake")
vcpkg_from_git(
    OUT_SOURCE_PATH SOURCE_PATH
    URL "${OPENSU_SDL_REPOSITORY}"
    REF "${OPENSU_SDL_COMMIT}"
)

string(COMPARE EQUAL "${VCPKG_LIBRARY_LINKAGE}" "static" SDL_STATIC)
string(COMPARE EQUAL "${VCPKG_LIBRARY_LINKAGE}" "dynamic" SDL_SHARED)
vcpkg_check_features(OUT_FEATURE_OPTIONS FEATURE_OPTIONS FEATURES vulkan SDL_VULKAN)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        ${FEATURE_OPTIONS}
        "-DSDL_STATIC=${SDL_STATIC}"
        "-DSDL_SHARED=${SDL_SHARED}"
        -DSDL_LIBC=ON
        -DSDL_TEST_LIBRARY=OFF
        -DSDL_TESTS=OFF
        "-DSDL_INSTALL_CMAKEDIR_ROOT=share/${PORT}"
        -DSDL_REVISION=vcpkg
        "-DSDL_VENDOR_INFO=openSU fork ${OPENSU_SDL_COMMIT}"
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup()
vcpkg_fixup_pkgconfig()

file(REMOVE_RECURSE
    "${CURRENT_PACKAGES_DIR}/debug/include"
    "${CURRENT_PACKAGES_DIR}/debug/share"
)
vcpkg_install_copyright(
    FILE_LIST
        "${SOURCE_PATH}/LICENSE.txt"
        "${SOURCE_PATH}/src/hidapi/LICENSE-bsd.txt"
        "${SOURCE_PATH}/src/video/stb_image.h"
        "${SOURCE_PATH}/src/video/yuv2rgb/LICENSE"
        "${SOURCE_PATH}/include/SDL3/SDL_opengles2_gl2.h"
        "${SOURCE_PATH}/include/SDL3/SDL_opengles2_gl2platform.h"
    COMMENT "SDL_opengles2_gl2platform.h is licensed under Apache-2.0; see https://www.apache.org/licenses/LICENSE-2.0."
)
