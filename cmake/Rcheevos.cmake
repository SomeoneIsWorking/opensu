# rcheevos (MIT), RetroAchievements' own client library: its server's requests, the hashes games are
# known by and the runtime that watches a game's memory. Built from its sources at a pinned commit;
# FETCHCONTENT_SOURCE_DIR_RCHEEVOS points at a checkout for an offline build.

include(FetchContent)

# v12.5.0
set(OPENSU_RCHEEVOS_COMMIT "1433173220a7eaede6a9ed7a18e94117be1821e0")

FetchContent_Declare(rcheevos
    GIT_REPOSITORY "https://github.com/RetroAchievements/rcheevos.git"
    GIT_TAG "${OPENSU_RCHEEVOS_COMMIT}"
    # It has no CMakeLists.txt; this only fetches it.
    SOURCE_SUBDIR "no-cmake"
)
FetchContent_MakeAvailable(rcheevos)

set(OPENSU_RCHEEVOS_SOURCES
    rc_client.c rc_compat.c rc_libretro.c rc_util.c rc_version.c
    rapi/rc_api_common.c rapi/rc_api_info.c rapi/rc_api_runtime.c rapi/rc_api_user.c
    rcheevos/alloc.c rcheevos/condition.c rcheevos/condset.c rcheevos/consoleinfo.c rcheevos/format.c
    rcheevos/lboard.c rcheevos/memref.c rcheevos/operand.c rcheevos/rc_validate.c
    rcheevos/richpresence.c rcheevos/runtime.c rcheevos/runtime_progress.c rcheevos/trigger.c
    rcheevos/value.c
    rhash/aes.c rhash/cdreader.c rhash/hash.c rhash/hash_disc.c rhash/hash_encrypted.c
    rhash/hash_rom.c rhash/hash_zip.c rhash/md5.c)
list(TRANSFORM OPENSU_RCHEEVOS_SOURCES PREPEND "${rcheevos_SOURCE_DIR}/src/")

add_library(opensu_rcheevos STATIC ${OPENSU_RCHEEVOS_SOURCES})
add_library(opensu::rcheevos ALIAS opensu_rcheevos)
target_include_directories(opensu_rcheevos SYSTEM
    PUBLIC "${rcheevos_SOURCE_DIR}/include" "${rcheevos_SOURCE_DIR}/src")
target_compile_definitions(opensu_rcheevos PUBLIC RC_CLIENT_SUPPORTS_HASH RC_DISABLE_LUA)
target_link_libraries(opensu_rcheevos PRIVATE opensu::libretro_header)
