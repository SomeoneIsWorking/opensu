# Each dependency's source at its pinned commit, fetched once into a cache every prefix build shares
# (OPENSU_SOURCE_CACHE: this machine's, the build image's and the AppImage container's), with
# only that commit, the named submodules at depth 1 and, for a meson project, every wrapped
# subproject it reaches, then copied into the build tree so a build that writes into its source
# never touches the cache.

set(OPENSU_SOURCE_CACHE "${CMAKE_BINARY_DIR}/sources" CACHE PATH
    "Where pinned dependency sources are fetched once and kept")

# No auto gc: its detached repack would rewrite .git under the copy into the build tree.
function(opensu_git)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -c gc.auto=0 ${ARGN} RESULT_VARIABLE failed)
    if(failed)
        message(FATAL_ERROR "git ${ARGN} failed")
    endif()
endfunction()

function(opensu_meson meson dir)
    execute_process(COMMAND "${meson}" ${ARGN} WORKING_DIRECTORY "${dir}" RESULT_VARIABLE failed)
    if(failed)
        message(FATAL_ERROR "meson ${ARGN} failed in ${dir}")
    endif()
endfunction()

# opensu_pinned_source(<dir> REPOSITORY <url> COMMIT <sha> [SUBMODULES <path>... | RECURSE]
#                           [MESON <meson> [SKIP_WRAPS <name>...]])
# leaves the pinned tree at <dir>: RECURSE takes every submodule, recursively; SUBMODULES the named
# ones; neither, none. MESON downloads every wrapped subproject the tree reaches, nested ones
# included, with that meson, except the nested ones SKIP_WRAPS names: those only a subproject's own
# tests ask for, as optional, so a host that is down never stops the build.
function(opensu_pinned_source dir)
    cmake_parse_arguments(PARSE_ARGV 1 arg "RECURSE" "REPOSITORY;COMMIT;MESON"
                          "SUBMODULES;SKIP_WRAPS")
    get_filename_component(name "${arg_REPOSITORY}" NAME_WE)
    set(entry "${OPENSU_SOURCE_CACHE}/${name}-${arg_COMMIT}")
    file(MAKE_DIRECTORY "${OPENSU_SOURCE_CACHE}")
    file(LOCK "${entry}.lock" GUARD FUNCTION TIMEOUT 3600)
    if(NOT EXISTS "${entry}/.git")
        set(partial "${entry}.partial")
        file(REMOVE_RECURSE "${partial}")
        opensu_git(init -q "${partial}")
        opensu_git(-C "${partial}" remote add origin "${arg_REPOSITORY}")
        opensu_git(-C "${partial}" fetch -q --depth 1 origin "${arg_COMMIT}")
        opensu_git(-C "${partial}" checkout -q --detach FETCH_HEAD)
        file(RENAME "${partial}" "${entry}")
    endif()
    if(arg_RECURSE)
        opensu_git(-C "${entry}" submodule update -q --init --recursive --depth 1)
    elseif(arg_SUBMODULES)
        opensu_git(-C "${entry}" submodule update -q --init --depth 1 -- ${arg_SUBMODULES})
    endif()
    if(arg_MESON)
        # A wrap a subproject brings is looked up in the top project's subprojects/.
        file(GLOB nested RELATIVE "${entry}" "${entry}/subprojects/*/subprojects/*.wrap")
        foreach(wrap IN LISTS nested)
            get_filename_component(wrapped "${wrap}" NAME_WE)
            if(wrapped IN_LIST arg_SKIP_WRAPS)
                file(REMOVE "${entry}/${wrap}")
                continue()
            endif()
            if(NOT EXISTS "${entry}/subprojects/${wrapped}"
               AND NOT EXISTS "${entry}/subprojects/${wrapped}.wrap")
                opensu_meson("${arg_MESON}" "${entry}" wrap promote "${wrap}")
            endif()
        endforeach()
        opensu_meson("${arg_MESON}" "${entry}" subprojects download)
    endif()
    file(REMOVE_RECURSE "${dir}")
    get_filename_component(parent "${dir}" DIRECTORY)
    file(MAKE_DIRECTORY "${parent}")
    file(COPY "${entry}/" DESTINATION "${dir}")
endfunction()
