# PyroWave, remote play's video codec (Vulkan compute wavelets, intra-only): the pinned fork's C API,
# `libpyrowave-shared`, from the shared third-party prefix (cmake/thirdparty, built by
# `tools.check deps`), found as `find_package(PaintedWallPyroWave)`. The library is staged where the
# executables load it, in the build tree as installed: `<prefix>/<libdir>/paintedwall/` on Linux, which
# Painted Wall's RPATH names; the app's Frameworks on macOS (`@executable_path/../Frameworks`); beside
# `paintedwall.exe` on Windows, whose tests find it through PATH (`paintedwall_pyrowave_path`).
#
# `<prefix>/<libdir>/paintedwall/` too on Android, from where the package puts it beside libmain.so.
#
# PAINTEDWALL_BUILD_PYROWAVE=OFF builds without it (`tools.check --pyrowave off`): remote play then
# codes video with the hardware codecs alone, and a machine without one refuses it with the reason.

include(GNUInstallDirs)
include(ThirdParty)

option(PAINTEDWALL_BUILD_PYROWAVE
    "Use the pinned PyroWave fork remote play encodes and decodes video with. OFF codes remote play's \
video with the hardware codecs alone" ON)

if(WIN32)
    set(PAINTEDWALL_PYROWAVE_DIR "${CMAKE_INSTALL_BINDIR}")
elseif(APPLE)
    set(PAINTEDWALL_PYROWAVE_DIR "${CMAKE_INSTALL_LIBDIR}")
else()
    set(PAINTEDWALL_PYROWAVE_DIR "${CMAKE_INSTALL_LIBDIR}/paintedwall")
endif()

function(paintedwall_add_pyrowave)
    paintedwall_require_thirdparty(PaintedWallPyroWave "${PAINTEDWALL_PYROWAVE_COMMIT}" PAINTEDWALL_BUILD_PYROWAVE)
    # Beside paintedwall.exe in the build tree, where Windows looks first.
    if(WIN32)
        set(staged "${CMAKE_BINARY_DIR}/src/${PaintedWallPyroWave_SONAME}")
    else()
        set(staged "${CMAKE_BINARY_DIR}/${PAINTEDWALL_PYROWAVE_DIR}/${PaintedWallPyroWave_SONAME}")
    endif()
    add_custom_command(OUTPUT "${staged}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PaintedWallPyroWave_LIBRARY}" "${staged}"
        DEPENDS "${PaintedWallPyroWave_LIBRARY}"
        COMMENT "Staging PyroWave"
        VERBATIM)
    add_custom_target(paintedwall_pyrowave DEPENDS "${staged}")

    add_library(paintedwall_pyrowave_library SHARED IMPORTED GLOBAL)
    add_library(paintedwall::pyrowave ALIAS paintedwall_pyrowave_library)
    set_target_properties(paintedwall_pyrowave_library PROPERTIES
        IMPORTED_LOCATION "${staged}"
        IMPORTED_SONAME "${PaintedWallPyroWave_SONAME}"
        INTERFACE_INCLUDE_DIRECTORIES "${PaintedWallPyroWave_INCLUDE_DIR}")
    if(WIN32)
        set_target_properties(paintedwall_pyrowave_library PROPERTIES
            IMPORTED_IMPLIB "${PaintedWallPyroWave_IMPORT_LIBRARY}")
    elseif(APPLE)
        # So CMake gives the build tree's executables an rpath to the staged library.
        set_target_properties(paintedwall_pyrowave_library PROPERTIES
            IMPORTED_SONAME "@rpath/${PaintedWallPyroWave_SONAME}")
    endif()
    set(PAINTEDWALL_PYROWAVE_STAGED "${staged}" PARENT_SCOPE)

    install(FILES "${staged}" DESTINATION "${PAINTEDWALL_PYROWAVE_DIR}")
endfunction()

# On Windows, the tests in `directory` and below find the staged PyroWave through PATH.
function(paintedwall_pyrowave_path directory)
    if(NOT WIN32 OR NOT TARGET paintedwall::pyrowave)
        return()
    endif()
    get_filename_component(folder "${PAINTEDWALL_PYROWAVE_STAGED}" DIRECTORY)
    get_property(tests DIRECTORY "${directory}" PROPERTY TESTS)
    if(tests)
        set_property(TEST ${tests} DIRECTORY "${directory}" APPEND PROPERTY
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${folder}")
    endif()
    get_property(children DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    foreach(child IN LISTS children)
        paintedwall_pyrowave_path("${child}")
    endforeach()
endfunction()

if(PAINTEDWALL_BUILD_PYROWAVE)
    paintedwall_add_pyrowave()
endif()
