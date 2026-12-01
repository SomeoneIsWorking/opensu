add_library(paintedwall_config STATIC config.cpp arguments.cpp locations_adopt.cpp)
add_library(paintedwall::config ALIAS paintedwall_config)
# The user directories and Painted Wall's own files: Lucent's resolvers and the executable's folder on the
# desktop; the Activity's storage and the APK's native libraries on Android.
if(ANDROID)
    target_sources(paintedwall_config PRIVATE locations_android.cpp install_layout_android.cpp)
else()
    target_sources(paintedwall_config PRIVATE locations.cpp install_layout_beside.cpp)
endif()
target_include_directories(paintedwall_config PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_config PUBLIC paintedwall::command paintedwall::device lucent::lucent PRIVATE paintedwall::clock PkgConfig::SDL3)
target_compile_features(paintedwall_config PUBLIC cxx_std_20)
target_compile_definitions(paintedwall_config PUBLIC PAINTEDWALL_GAMESCOPE_RELATIVE="${PAINTEDWALL_GAMESCOPE_RELATIVE}"
    PAINTEDWALL_DBUS_PROXY_RELATIVE="${PAINTEDWALL_DBUS_PROXY_RELATIVE}"
    PAINTEDWALL_LIBRASHADER_RELATIVE="${PAINTEDWALL_LIBRASHADER_RELATIVE}"
    PAINTEDWALL_ASSETS_RELATIVE="${CMAKE_INSTALL_DATADIR}/paintedwall"
    PAINTEDWALL_EXECUTABLE_SUFFIX="${CMAKE_EXECUTABLE_SUFFIX}")
# The folder each OS's directories name: Linux spells its XDG folders in lower case.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(paintedwall_config PRIVATE PAINTEDWALL_LOCATION_NAME="paintedwall"
        PAINTEDWALL_FORMER_LOCATION_NAME="opensu")
else()
    target_compile_definitions(paintedwall_config PRIVATE PAINTEDWALL_LOCATION_NAME="Painted Wall"
        PAINTEDWALL_FORMER_LOCATION_NAME="openSU")
endif()
