# librashader, which runs libretro slang shader presets in paintedwall-retro: the C API of the pinned
# fork, built with cargo (Vulkan runtime only). A Windows build targets x86_64-pc-windows-msvc with
# clang-cl and lld-link, also from a Linux host through the xwin SDK; an Android build targets the
# ABI's Rust target with the NDK's clang. The runtime is MPL-2.0 (or GPL-3). Static linking is not
# supported upstream.

# The release the fork's MSRV names (Rust 1.88 without wgpu).
set(PAINTEDWALL_LIBRASHADER_RUST_MINIMUM "1.88")

# cargo, refused below the fork's MSRV.
function(paintedwall_librashader_cargo out)
    find_program(PAINTEDWALL_CARGO cargo HINTS "$ENV{CARGO_HOME}/bin" "$ENV{HOME}/.cargo/bin")
    set(install_hint
        "Install Rust ${PAINTEDWALL_LIBRASHADER_RUST_MINIMUM} or newer: `sudo dnf install cargo` \
(Fedora), or rustup (https://rustup.rs) on Debian/Ubuntu, whose packaged Rust is older. To build \
Painted Wall without shader presets, configure it with -DPAINTEDWALL_BUILD_LIBRASHADER=OFF.")
    if(NOT PAINTEDWALL_CARGO)
        message(FATAL_ERROR "librashader needs cargo. ${install_hint}")
    endif()
    execute_process(COMMAND "${PAINTEDWALL_CARGO}" --version
        OUTPUT_VARIABLE version RESULT_VARIABLE failed OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(failed OR NOT version MATCHES "^cargo ([0-9]+\\.[0-9]+)")
        message(FATAL_ERROR "${PAINTEDWALL_CARGO} --version failed (${version}). ${install_hint}")
    endif()
    if(CMAKE_MATCH_1 VERSION_LESS PAINTEDWALL_LIBRASHADER_RUST_MINIMUM)
        message(FATAL_ERROR "librashader needs Rust ${PAINTEDWALL_LIBRASHADER_RUST_MINIMUM}; this is "
            "${version}. ${install_hint}")
    endif()
    get_filename_component(cargo_dir "${PAINTEDWALL_CARGO}" DIRECTORY)
    find_program(PAINTEDWALL_RUSTC rustc HINTS "${cargo_dir}" NO_DEFAULT_PATH)
    find_program(PAINTEDWALL_RUSTC rustc)
    execute_process(COMMAND "${PAINTEDWALL_RUSTC}" -vV
        OUTPUT_VARIABLE rustc_info RESULT_VARIABLE failed)
    if(failed OR NOT rustc_info MATCHES "host: ([^\n]+)")
        message(FATAL_ERROR "${PAINTEDWALL_RUSTC} -vV failed (${rustc_info}). ${install_hint}")
    endif()
    string(TOUPPER "${CMAKE_MATCH_1}" host)
    string(REPLACE "-" "_" host "${host}")
    set(${out} "${PAINTEDWALL_CARGO}" PARENT_SCOPE)
    # Cargo links build scripts with `cc` unless told otherwise; images with only Clang have none.
    set(${out}_linker_variable "CARGO_TARGET_${host}_LINKER" PARENT_SCOPE)
endfunction()

paintedwall_librashader_cargo(cargo)
set(root "${CMAKE_BINARY_DIR}/librashader")
set(library "${CMAKE_SHARED_LIBRARY_PREFIX}librashader_capi${CMAKE_SHARED_LIBRARY_SUFFIX}")

if(WIN32)
    # The glslang and SPIRV-Cross crates build with the target's clang-cl; the host's own
    # compiler and linker stay cargo's defaults for build scripts.
    set(rust_target "x86_64-pc-windows-msvc")
    set(built "${root}/target/${rust_target}/optimized/${library}")
    set(cargo_env
        "CC_x86_64_pc_windows_msvc=${CMAKE_C_COMPILER}"
        "CXX_x86_64_pc_windows_msvc=${CMAKE_CXX_COMPILER}"
        # SPIRV-Cross throws; clang-cl, unlike cl, refuses `try` without /EHsc.
        "CXXFLAGS_x86_64_pc_windows_msvc=/EHsc"
        "CARGO_TARGET_X86_64_PC_WINDOWS_MSVC_LINKER=${CMAKE_LINKER}")
    # From a Linux host the SDK is the xwin tree, which clang-cl and lld-link read from
    # INCLUDE and LIB.
    if(PAINTEDWALL_WINDOWS_INCLUDE_DIRS)
        list(JOIN PAINTEDWALL_WINDOWS_INCLUDE_DIRS "|" include_dirs)
        list(JOIN PAINTEDWALL_WINDOWS_LIB_DIRS "|" lib_dirs)
        list(APPEND cargo_env "INCLUDE=${include_dirs}" "LIB=${lib_dirs}")
    endif()
    set(target_args --target "${rust_target}")
elseif(ANDROID)
    # The NDK's API-level clang wrappers compile the crates' C and C++ and link the library;
    # build scripts stay on the host's own linker.
    if(ANDROID_ABI STREQUAL "arm64-v8a")
        set(rust_target "aarch64-linux-android")
    elseif(ANDROID_ABI STREQUAL "x86_64")
        set(rust_target "x86_64-linux-android")
    else()
        message(FATAL_ERROR "librashader has no Rust target for ${ANDROID_ABI}")
    endif()
    string(TOUPPER "${rust_target}" target_variable)
    string(REPLACE "-" "_" target_variable "${target_variable}")
    string(REPLACE "-" "_" target_suffix "${rust_target}")
    set(clang "${ANDROID_TOOLCHAIN_ROOT}/bin/${rust_target}${ANDROID_PLATFORM_LEVEL}-clang")
    set(built "${root}/target/${rust_target}/optimized/${library}")
    set(cargo_env
        "CC_${target_suffix}=${clang}"
        "CXX_${target_suffix}=${clang}++"
        "AR_${target_suffix}=${ANDROID_TOOLCHAIN_ROOT}/bin/llvm-ar"
        "CARGO_TARGET_${target_variable}_LINKER=${clang}")
    set(target_args --target "${rust_target}")
else()
    set(built "${root}/target/optimized/${library}")
    # The glslang and SPIRV-Cross crates compile C and C++ with the project's compilers.
    set(cargo_env "CC=${CMAKE_C_COMPILER}" "CXX=${CMAKE_CXX_COMPILER}"
        "${cargo_linker_variable}=${CMAKE_C_COMPILER}")
    set(target_args "")
endif()

paintedwall_pinned_source("${root}/source"
    REPOSITORY "${PAINTEDWALL_LIBRASHADER_REPOSITORY}" COMMIT "${PAINTEDWALL_LIBRASHADER_COMMIT}")
ExternalProject_Add(paintedwall_librashader
    SOURCE_DIR "${root}/source"
    BINARY_DIR "${root}/source"
    CONFIGURE_COMMAND ""
    BUILD_COMMAND "${CMAKE_COMMAND}" -E env ${cargo_env} "CARGO_TARGET_DIR=${root}/target"
        "${cargo}" build --locked --manifest-path "${root}/source/Cargo.toml"
        --package librashader-capi --profile optimized --no-default-features
        --features runtime-vulkan ${target_args}
    BUILD_BYPRODUCTS "${built}"
    INSTALL_COMMAND ""
    LIST_SEPARATOR "|"
    USES_TERMINAL_BUILD ON
)

file(CONFIGURE OUTPUT "${root}/PaintedWallLibrashaderConfig.cmake" @ONLY CONTENT [=[
# librashader from Painted Wall's shared third-party prefix, at the commit Painted Wall pins.
get_filename_component(_paintedwall_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(PaintedWallLibrashader_COMMIT "@PAINTEDWALL_LIBRASHADER_COMMIT@")
set(PaintedWallLibrashader_LIBRARY "${_paintedwall_prefix}/lib/@library@")
unset(_paintedwall_prefix)
]=])
install(FILES "${built}" DESTINATION lib)
install(FILES "${root}/PaintedWallLibrashaderConfig.cmake" DESTINATION lib/cmake/PaintedWallLibrashader)
