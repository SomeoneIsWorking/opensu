# Wiping secrets from memory, account secrets (the desktop's keyring when the build has one, else
# an owner-only file) and the primitives secrets are made and sealed with.
add_library(paintedwall_secrets STATIC secret.cpp secret_store.cpp crypto.cpp)
add_library(paintedwall::secrets ALIAS paintedwall_secrets)
target_include_directories(paintedwall_secrets PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_secrets PRIVATE paintedwall::fileio lucent::lucent OpenSSL::Crypto)
target_compile_features(paintedwall_secrets PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_secrets)

# libsecret is the Secret Service on Linux. AUTO uses it when found; ON refuses to build without it.
set(PAINTEDWALL_SECRET_SERVICE AUTO CACHE STRING "Keep secrets in the Secret Service (AUTO, ON, OFF)")
set_property(CACHE PAINTEDWALL_SECRET_SERVICE PROPERTY STRINGS AUTO ON OFF)
set(paintedwall_libsecret OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT PAINTEDWALL_SECRET_SERVICE STREQUAL "OFF")
    pkg_check_modules(LIBSECRET IMPORTED_TARGET libsecret-1)
    set(paintedwall_libsecret ${LIBSECRET_FOUND})
endif()
if(PAINTEDWALL_SECRET_SERVICE STREQUAL "ON" AND NOT paintedwall_libsecret)
    paintedwall_missing_package("PAINTEDWALL_SECRET_SERVICE=ON needs libsecret"
        FEDORA libsecret-devel DEBIAN libsecret-1-dev ARCH libsecret
        OTHERWISE "configure with -DPAINTEDWALL_SECRET_SERVICE=AUTO to keep secrets in an owner-only file")
endif()
if(paintedwall_libsecret)
    target_sources(paintedwall_secrets PRIVATE secret_service_libsecret.cpp)
    target_link_libraries(paintedwall_secrets PRIVATE PkgConfig::LIBSECRET)
else()
    target_sources(paintedwall_secrets PRIVATE secret_service_none.cpp)
endif()
