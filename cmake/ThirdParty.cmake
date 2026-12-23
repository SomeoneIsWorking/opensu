# The third-party code openSU builds against or ships through the shared prefix (cmake/thirdparty):
# the pinned commits, which that build reads too, and finding them there.

set(OPENSU_PYROWAVE_REPOSITORY "https://github.com/SomeoneIsWorking/pyrowave.git")
set(OPENSU_PYROWAVE_COMMIT "c2c6a4fbb0b7f02898260c3a347c6994b8d8b0c7")
set(OPENSU_GRANITE_REPOSITORY "https://github.com/SomeoneIsWorking/Granite.git")
set(OPENSU_GRANITE_COMMIT "50e424ce93d80d8bd07b60f88edfdcce73c0a59b")
set(OPENSU_LIBRASHADER_REPOSITORY "https://github.com/SomeoneIsWorking/librashader.git")
set(OPENSU_LIBRASHADER_COMMIT "271ac2ead5a9ace657f6edd7f670382073b8b269")
set(OPENSU_GAMESCOPE_REPOSITORY "https://github.com/SomeoneIsWorking/gamescope.git")
set(OPENSU_GAMESCOPE_COMMIT "986354f6a74bcca2b649386b548e39e8cc1b534a")
set(OPENSU_DBUS_PROXY_REPOSITORY "https://github.com/SomeoneIsWorking/xdg-dbus-proxy.git")
set(OPENSU_DBUS_PROXY_COMMIT "3afd67be4531c69865780efc37e8ddf75c62d7b1")
set(OPENSU_OPUS_REPOSITORY "https://github.com/xiph/opus.git")
set(OPENSU_OPUS_COMMIT "ddbe48383984d56acd9e1ab6a090c54ca6b735a6")
set(OPENSU_SDL_REPOSITORY "https://github.com/SomeoneIsWorking/SDL.git")
set(OPENSU_SDL_COMMIT "eb4f55104aae2e2ed1189a4dbc2d333fd3b6a060")
set(OPENSU_SDL_TTF_REPOSITORY "https://github.com/libsdl-org/SDL_ttf.git")
set(OPENSU_SDL_TTF_COMMIT "a1ce3670aec736ecbf0936c43f2f0cc53aa61e5b")
set(OPENSU_SDL_IMAGE_REPOSITORY "https://github.com/SomeoneIsWorking/SDL_image.git")
set(OPENSU_SDL_IMAGE_COMMIT "fda095f4edf9d24ec6c408868dff55fc07c9ddf3")
set(OPENSU_LIBZT_REPOSITORY "https://github.com/SomeoneIsWorking/libzt.git")
set(OPENSU_LIBZT_COMMIT "6e74b6510af9bf00469f329075a17f6622edf132")

# Finds `package` (its variables set in the caller's scope); a prefix built from other pins is
# refused rather than shipped.
macro(opensu_require_thirdparty package commit)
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
