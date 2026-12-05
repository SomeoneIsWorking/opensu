# The third-party code Painted Wall builds against or ships through the shared prefix (cmake/thirdparty):
# the pinned commits, which that build reads too, and finding them there.

set(PAINTEDWALL_PYROWAVE_REPOSITORY "https://github.com/SomeoneIsWorking/pyrowave.git")
set(PAINTEDWALL_PYROWAVE_COMMIT "c2c6a4fbb0b7f02898260c3a347c6994b8d8b0c7")
set(PAINTEDWALL_GRANITE_REPOSITORY "https://github.com/SomeoneIsWorking/Granite.git")
set(PAINTEDWALL_GRANITE_COMMIT "50e424ce93d80d8bd07b60f88edfdcce73c0a59b")
set(PAINTEDWALL_LIBRASHADER_REPOSITORY "https://github.com/SomeoneIsWorking/librashader.git")
set(PAINTEDWALL_LIBRASHADER_COMMIT "271ac2ead5a9ace657f6edd7f670382073b8b269")
set(PAINTEDWALL_GAMESCOPE_REPOSITORY "https://github.com/SomeoneIsWorking/gamescope.git")
set(PAINTEDWALL_GAMESCOPE_COMMIT "5b921dd21bcb7ee69ff658b91b862c5543cd8b39")
set(PAINTEDWALL_DBUS_PROXY_REPOSITORY "https://github.com/SomeoneIsWorking/xdg-dbus-proxy.git")
set(PAINTEDWALL_DBUS_PROXY_COMMIT "3afd67be4531c69865780efc37e8ddf75c62d7b1")
set(PAINTEDWALL_OPUS_REPOSITORY "https://github.com/xiph/opus.git")
set(PAINTEDWALL_OPUS_COMMIT "ddbe48383984d56acd9e1ab6a090c54ca6b735a6")
set(PAINTEDWALL_SDL_REPOSITORY "https://github.com/SomeoneIsWorking/SDL.git")
set(PAINTEDWALL_SDL_COMMIT "6bb22ff47998cd40fb122dacadbf4276c75a25b8")
set(PAINTEDWALL_SDL_TTF_REPOSITORY "https://github.com/libsdl-org/SDL_ttf.git")
set(PAINTEDWALL_SDL_TTF_COMMIT "a1ce3670aec736ecbf0936c43f2f0cc53aa61e5b")
set(PAINTEDWALL_SDL_IMAGE_REPOSITORY "https://github.com/libsdl-org/SDL_image.git")
set(PAINTEDWALL_SDL_IMAGE_COMMIT "0891fc30428b518e7d018677bd6fa95c1a50f4c6")
set(PAINTEDWALL_LIBZT_REPOSITORY "https://github.com/SomeoneIsWorking/libzt.git")
set(PAINTEDWALL_LIBZT_COMMIT "6e74b6510af9bf00469f329075a17f6622edf132")

# Finds `package` (its variables set in the caller's scope); a prefix built from other pins is
# refused rather than shipped.
macro(paintedwall_require_thirdparty package commit)
    # Found afresh from CMAKE_PREFIX_PATH on every configure, not from the prefix it named before.
    unset(${package}_DIR CACHE)
    find_package(${package} CONFIG)
    if(NOT ${package}_FOUND)
        message(FATAL_ERROR "${package} is not in CMAKE_PREFIX_PATH (${CMAKE_PREFIX_PATH}). Build "
            "the shared third-party prefix with `uv run --frozen python -m tools.check deps` and "
            "configure with the CMAKE_PREFIX_PATH it prints, or configure with ${ARGN}=OFF.")
    endif()
    if(NOT "${${package}_COMMIT}" STREQUAL "${commit}")
        message(FATAL_ERROR "${${package}_DIR} holds ${package} ${${package}_COMMIT}, not the "
            "pinned ${commit}; `uv run --frozen python -m tools.check deps` builds the pinned one")
    endif()
endmacro()
