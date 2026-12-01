# Windows x64 with clang-cl, the MSVC STL and the Windows SDK. On Windows the SDK comes from the
# environment (a Visual Studio developer shell); elsewhere from an `xwin splat` tree, so a Linux host
# compiles and links the Windows build without Visual Studio.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

# vcpkg builds its ports with a cleaned PATH, so on Windows the tools are named by their full path
# in LLVM's own install folder.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(_llvm_hints HINTS "$ENV{ProgramFiles}/LLVM/bin")
else()
    set(_llvm_hints "")
endif()
find_program(PAINTEDWALL_CLANG_CL clang-cl ${_llvm_hints} REQUIRED)
find_program(PAINTEDWALL_LLD_LINK lld-link ${_llvm_hints} REQUIRED)
find_program(PAINTEDWALL_LLVM_LIB llvm-lib ${_llvm_hints} REQUIRED)
find_program(PAINTEDWALL_LLVM_RC llvm-rc ${_llvm_hints} REQUIRED)
find_program(PAINTEDWALL_LLVM_MT llvm-mt ${_llvm_hints} REQUIRED)
set(CMAKE_C_COMPILER "${PAINTEDWALL_CLANG_CL}")
set(CMAKE_CXX_COMPILER "${PAINTEDWALL_CLANG_CL}")
set(CMAKE_LINKER "${PAINTEDWALL_LLD_LINK}")
set(CMAKE_AR "${PAINTEDWALL_LLVM_LIB}")
set(CMAKE_RC_COMPILER "${PAINTEDWALL_LLVM_RC}")
set(CMAKE_MT "${PAINTEDWALL_LLVM_MT}")

if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(PAINTEDWALL_XWIN_ROOT "$ENV{HOME}/.local/share/xwin" CACHE PATH "An `xwin splat` output")
    if(NOT EXISTS "${PAINTEDWALL_XWIN_ROOT}/crt/include")
        message(FATAL_ERROR
            "No Windows SDK at ${PAINTEDWALL_XWIN_ROOT}. Install xwin (`cargo install xwin --locked`) "
            "and run `xwin --accept-license --arch x86_64 splat --output ${PAINTEDWALL_XWIN_ROOT}`")
    endif()
    # Also read by the librashader build, whose cargo gets them as INCLUDE and LIB.
    set(PAINTEDWALL_WINDOWS_INCLUDE_DIRS
        "${PAINTEDWALL_XWIN_ROOT}/crt/include"
        "${PAINTEDWALL_XWIN_ROOT}/sdk/include/ucrt"
        "${PAINTEDWALL_XWIN_ROOT}/sdk/include/um"
        "${PAINTEDWALL_XWIN_ROOT}/sdk/include/shared"
        "${PAINTEDWALL_XWIN_ROOT}/sdk/include/winrt")
    set(PAINTEDWALL_WINDOWS_LIB_DIRS
        "${PAINTEDWALL_XWIN_ROOT}/crt/lib/x86_64"
        "${PAINTEDWALL_XWIN_ROOT}/sdk/lib/um/x86_64"
        "${PAINTEDWALL_XWIN_ROOT}/sdk/lib/ucrt/x86_64")
    # A link through the compiler driver (meson's checks) uses lld-link too.
    set(_xwin_flags "-fuse-ld=lld")
    set(_xwin_rc_flags "")
    foreach(dir IN LISTS PAINTEDWALL_WINDOWS_INCLUDE_DIRS)
        string(APPEND _xwin_flags " /imsvc \"${dir}\"")
        string(APPEND _xwin_rc_flags " /I \"${dir}\"")
    endforeach()
    set(CMAKE_C_FLAGS_INIT "${_xwin_flags}")
    set(CMAKE_CXX_FLAGS_INIT "${_xwin_flags}")
    set(CMAKE_RC_FLAGS_INIT "${_xwin_rc_flags}")
    set(_xwin_link "")
    foreach(dir IN LISTS PAINTEDWALL_WINDOWS_LIB_DIRS)
        string(APPEND _xwin_link " /libpath:\"${dir}\"")
    endforeach()
    set(CMAKE_EXE_LINKER_FLAGS_INIT "${_xwin_link}")
    set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_xwin_link}")
    set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_xwin_link}")
    # xwin carries the release CRT only.
    set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
    set(CMAKE_TRY_COMPILE_CONFIGURATION Release)
    # The host's own .pc files describe Linux libraries.
    set(ENV{PKG_CONFIG_LIBDIR} "")
endif()
