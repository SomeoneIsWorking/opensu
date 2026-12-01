# The SDL fork (zlib), from its pinned commit: SDL 3.4.18 whose GPU API also wraps a DMA-BUF
# plane as a texture on Vulkan, with SDL_ttf and SDL_image (zlib, upstream releases) built against
# it, so every library linking SDL3 comes from one directory. Built shared, with every backend
# each finds in the build environment (tools.check's build image installs Fedora's build
# dependencies for them), relocatable, and installed under `paintedwall-sdl/` so nothing finds them by
# accident through CMAKE_PREFIX_PATH.

set(root "${CMAKE_BINARY_DIR}/sdl")
set(stage "${root}/prefix")

paintedwall_pinned_source("${root}/source"
    REPOSITORY "${PAINTEDWALL_SDL_REPOSITORY}" COMMIT "${PAINTEDWALL_SDL_COMMIT}")
ExternalProject_Add(paintedwall_sdl
    SOURCE_DIR "${root}/source"
    BINARY_DIR "${root}/build"
    INSTALL_DIR "${stage}"
    CMAKE_ARGS
        "-DCMAKE_BUILD_TYPE=Release"
        "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
        "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DCMAKE_INSTALL_PREFIX=${stage}"
        "-DCMAKE_INSTALL_LIBDIR=lib"
        "-DSDL_SHARED=ON"
        "-DSDL_STATIC=OFF"
        "-DSDL_TEST_LIBRARY=OFF"
        "-DSDL_TESTS=OFF"
        "-DSDL_EXAMPLES=OFF"
        "-DSDL_RELOCATABLE=ON"
        "-DSDL_RPATH=OFF"
        "-DSDL_VENDOR_INFO=Painted Wall fork ${PAINTEDWALL_SDL_COMMIT}"
    USES_TERMINAL_BUILD ON
)

set(satellite_args
    "-DCMAKE_BUILD_TYPE=Release"
    "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
    "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
    "-DCMAKE_INSTALL_PREFIX=${stage}"
    "-DCMAKE_INSTALL_LIBDIR=lib"
    "-DCMAKE_PREFIX_PATH=${stage}"
    "-DBUILD_SHARED_LIBS=ON"
)

paintedwall_pinned_source("${root}/ttf-source"
    REPOSITORY "${PAINTEDWALL_SDL_TTF_REPOSITORY}" COMMIT "${PAINTEDWALL_SDL_TTF_COMMIT}")
ExternalProject_Add(paintedwall_sdl_ttf
    DEPENDS paintedwall_sdl
    SOURCE_DIR "${root}/ttf-source"
    BINARY_DIR "${root}/ttf-build"
    INSTALL_DIR "${stage}"
    CMAKE_ARGS ${satellite_args}
        "-DSDLTTF_VENDORED=OFF"
        "-DSDLTTF_STRICT=ON"
        "-DSDLTTF_HARFBUZZ=ON"
        "-DSDLTTF_PLUTOSVG=OFF"
        "-DSDLTTF_SAMPLES=OFF"
        "-DSDLTTF_RELOCATABLE=ON"
    USES_TERMINAL_BUILD ON
)

paintedwall_pinned_source("${root}/image-source"
    REPOSITORY "${PAINTEDWALL_SDL_IMAGE_REPOSITORY}" COMMIT "${PAINTEDWALL_SDL_IMAGE_COMMIT}")
ExternalProject_Add(paintedwall_sdl_image
    DEPENDS paintedwall_sdl
    SOURCE_DIR "${root}/image-source"
    BINARY_DIR "${root}/image-build"
    INSTALL_DIR "${stage}"
    CMAKE_ARGS ${satellite_args}
        "-DSDLIMAGE_VENDORED=OFF"
        "-DSDLIMAGE_SAMPLES=OFF"
        "-DSDLIMAGE_TESTS=OFF"
        "-DSDLIMAGE_RELOCATABLE=ON"
    USES_TERMINAL_BUILD ON
)

file(CONFIGURE OUTPUT "${root}/PaintedWallSDLConfig.cmake" @ONLY CONTENT [=[
# The SDL fork, SDL_ttf and SDL_image from Painted Wall's shared third-party prefix, at Painted Wall's pins.
get_filename_component(_paintedwall_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(PaintedWallSDL_COMMIT "@PAINTEDWALL_SDL_COMMIT@")
set(PaintedWallSDL_PKGCONFIG_DIR "${_paintedwall_prefix}/paintedwall-sdl/lib/pkgconfig")
set(PaintedWallSDL_LIBRARY_DIR "${_paintedwall_prefix}/paintedwall-sdl/lib")
unset(_paintedwall_prefix)
]=])
install(DIRECTORY "${stage}/" DESTINATION paintedwall-sdl)
install(FILES "${root}/PaintedWallSDLConfig.cmake" DESTINATION lib/cmake/PaintedWallSDL)
