# The interface's styles alone: pure, so a theme can name one.
add_library(opensu_interface_style STATIC interface_style.cpp)
add_library(opensu::interface_style ALIAS opensu_interface_style)
target_include_directories(opensu_interface_style PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(opensu_interface_style PUBLIC cxx_std_20)
opensu_warnings(opensu_interface_style)

add_library(opensu_config STATIC config.cpp cover_behind.cpp arguments.cpp locations_adopt.cpp)
add_library(opensu::config ALIAS opensu_config)
# The user directories and openSU's own files: Lucent's resolvers and the executable's folder on the
# desktop; the Activity's storage and the APK's native libraries on Android.
if(ANDROID)
    target_sources(opensu_config PRIVATE locations_android.cpp install_layout_android.cpp)
else()
    target_sources(opensu_config PRIVATE locations.cpp install_layout_beside.cpp)
endif()
target_include_directories(opensu_config PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(opensu_config PUBLIC opensu::command opensu::device opensu::interface_style lucent::lucent PRIVATE opensu::clock PkgConfig::SDL3)
target_compile_features(opensu_config PUBLIC cxx_std_20)
target_compile_definitions(opensu_config PUBLIC OPENSU_GAMESCOPE_RELATIVE="${OPENSU_GAMESCOPE_RELATIVE}"
    OPENSU_DBUS_PROXY_RELATIVE="${OPENSU_DBUS_PROXY_RELATIVE}"
    OPENSU_FUMAROLE_RELATIVE="${CMAKE_INSTALL_LIBEXECDIR}/opensu/fumarole"
    OPENSU_LIBRASHADER_RELATIVE="${OPENSU_LIBRASHADER_RELATIVE}"
    OPENSU_ASSETS_RELATIVE="${CMAKE_INSTALL_DATADIR}/opensu"
    OPENSU_EXECUTABLE_SUFFIX="${CMAKE_EXECUTABLE_SUFFIX}")
# Where a player's own apps are kept, under their home: macOS alone has one.
target_compile_definitions(opensu_config PRIVATE
    OPENSU_USER_APPLICATIONS="$<$<PLATFORM_ID:Darwin>:Applications>")
# The folder each OS's directories name: Linux spells its XDG folders in lower case.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(opensu_config PRIVATE OPENSU_LOCATION_NAME="opensu"
        OPENSU_FORMER_LOCATION_NAME="paintedwall")
else()
    target_compile_definitions(opensu_config PRIVATE OPENSU_LOCATION_NAME="openSU"
        OPENSU_FORMER_LOCATION_NAME="Painted Wall")
endif()
