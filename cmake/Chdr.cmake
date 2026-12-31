# libchdr (BSD-3-Clause), which reads CHD disc images and checks each block against the CRC the image keeps
# of it. Built from its sources at a pinned commit with the decoders it carries; FETCHCONTENT_SOURCE_DIR_LIBCHDR
# points at a checkout for an offline build.

include(FetchContent)

set(OPENSU_LIBCHDR_COMMIT "72db197125ab29f1ef3bec4066884ec0e10851c8")

set(CHDR_WANT_TESTS OFF CACHE BOOL "Build libchdr's tests")
set(CHDR_VERIFY_BLOCK_CRC ON CACHE BOOL "libchdr checks decoded blocks")
FetchContent_Declare(libchdr
    GIT_REPOSITORY "https://github.com/rtissera/libchdr.git"
    GIT_TAG "${OPENSU_LIBCHDR_COMMIT}"
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(libchdr)
