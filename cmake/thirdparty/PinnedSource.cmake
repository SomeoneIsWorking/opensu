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

# Copies into <entry> each subproject another entry of <pattern> holds for the same wrap, one that
# names a commit and patches nothing, so a new commit downloads only what it changed.
function(opensu_take_subprojects entry pattern)
    file(GLOB wraps "${entry}/subprojects/*.wrap")
    foreach(wrap IN LISTS wraps)
        get_filename_component(name "${wrap}" NAME_WE)
        file(READ "${wrap}" text)
        if(EXISTS "${entry}/subprojects/${name}" OR text MATCHES "\npatch_"
           OR NOT text MATCHES "\nrevision *= *[0-9a-f]+\n")
            continue()
        endif()
        file(GLOB others "${pattern}/subprojects/${name}.wrap")
        foreach(other IN LISTS others)
            get_filename_component(held "${other}" DIRECTORY)
            file(READ "${other}" same)
            # Meson leaves the hash file once a download is whole.
            if(same STREQUAL text AND EXISTS "${held}/${name}/.meson-subproject-wrap-hash.txt")
                file(COPY "${held}/${name}/" DESTINATION "${entry}/subprojects/${name}.partial")
                file(RENAME "${entry}/subprojects/${name}.partial" "${entry}/subprojects/${name}")
                break()
            endif()
        endforeach()
    endforeach()
endfunction()

# Fills the empty <entry> with the commit, the submodules and the wraps `opensu_pinned_source`'s
# arguments name.
function(opensu_fetch_source entry)
    cmake_parse_arguments(PARSE_ARGV 1 arg "RECURSE" "REPOSITORY;COMMIT;MESON;OTHERS"
                          "SUBMODULES;NESTED;SKIP_WRAPS")
    opensu_git(init -q "${entry}")
    opensu_git(-C "${entry}" remote add origin "${arg_REPOSITORY}")
    opensu_git(-C "${entry}" fetch -q --depth 1 origin "${arg_COMMIT}")
    opensu_git(-C "${entry}" checkout -q --detach FETCH_HEAD)
    if(arg_RECURSE)
        opensu_git(-C "${entry}" submodule update -q --init --recursive --depth 1)
    elseif(arg_SUBMODULES)
        opensu_git(-C "${entry}" submodule update -q --init --depth 1 -- ${arg_SUBMODULES})
    endif()
    if(arg_NESTED)
        opensu_git(-C "${entry}" submodule update -q --init --recursive --depth 1 -- ${arg_NESTED})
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
        opensu_take_subprojects("${entry}" "${arg_OTHERS}")
        opensu_meson("${arg_MESON}" "${entry}" subprojects download)
    endif()
endfunction()

# Sets <missing> to what of <wanted> the entry whose record is <record> does not hold.
function(opensu_missing_parts missing record wanted)
    set(held "")
    if(EXISTS "${record}")
        file(READ "${record}" held)
    endif()
    set(lacks "")
    foreach(part IN LISTS wanted)
        if(NOT part IN_LIST held AND NOT ("submodules" IN_LIST held AND NOT part STREQUAL "wraps"))
            list(APPEND lacks "${part}")
        endif()
    endforeach()
    set(${missing} "${lacks}" PARENT_SCOPE)
endfunction()

# opensu_pinned_source(<dir> REPOSITORY <url> COMMIT <sha>
#                           [SUBMODULES <path>... [NESTED <path>...] | RECURSE]
#                           [MESON <meson> [SKIP_WRAPS <name>...]])
# leaves the pinned tree at <dir>: RECURSE takes every submodule, recursively; SUBMODULES the named
# ones, and NESTED ones with their own submodules; neither, none. MESON downloads every wrapped
# subproject the tree reaches, nested ones included, with that meson, except the nested ones
# SKIP_WRAPS names: those only a subproject's own tests ask for, as optional, so a host that is
# down never stops the build.
function(opensu_pinned_source dir)
    cmake_parse_arguments(PARSE_ARGV 1 arg "RECURSE" "REPOSITORY;COMMIT;MESON"
                          "SUBMODULES;NESTED;SKIP_WRAPS")
    get_filename_component(name "${arg_REPOSITORY}" NAME_WE)
    set(entry "${OPENSU_SOURCE_CACHE}/${name}-${arg_COMMIT}")
    file(MAKE_DIRECTORY "${OPENSU_SOURCE_CACHE}")
    file(LOCK "${entry}.lock" GUARD FUNCTION TIMEOUT 3600)
    # What this one needs past the commit: components that share a commit name different submodules.
    set(wanted ${arg_SUBMODULES})
    foreach(path IN LISTS arg_NESTED)
        list(APPEND wanted "${path}/**")
    endforeach()
    if(arg_RECURSE)
        list(APPEND wanted submodules)
    endif()
    if(arg_MESON)
        list(APPEND wanted wraps)
    endif()
    set(record .git/opensu-fetched)
    opensu_missing_parts(missing "${entry}/${record}" "${wanted}")
    if(missing OR NOT EXISTS "${entry}/.git")
        # Fetched whole beside it and moved into place, so an entry that is there is whole, however
        # a fetch was stopped.
        set(partial "${entry}.partial")
        set(replaced "${entry}.replaced")
        file(REMOVE_RECURSE "${partial}" "${replaced}")
        opensu_fetch_source("${partial}" ${ARGN} OTHERS "${OPENSU_SOURCE_CACHE}/${name}-*")
        file(WRITE "${partial}/${record}" "${wanted}")
        if(EXISTS "${entry}")
            file(RENAME "${entry}" "${replaced}")
        endif()
        file(RENAME "${partial}" "${entry}")
        file(REMOVE_RECURSE "${replaced}")
    endif()
    file(REMOVE_RECURSE "${dir}")
    get_filename_component(parent "${dir}" DIRECTORY)
    file(MAKE_DIRECTORY "${parent}")
    file(COPY "${entry}/" DESTINATION "${dir}")
endfunction()
