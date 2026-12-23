# The updater's jobs: openSU's own release, its download and the installer that puts it in place
# (Android's, a Linux versioned install or AppImage); the openSU OS image; the player's Flatpaks.
add_library(opensu_update STATIC release_version.cpp self_update.cpp os_image.cpp
    flatpak_updates.cpp)
add_library(opensu::update ALIAS opensu_update)
target_include_directories(opensu_update PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_update PUBLIC opensu::library opensu::net
    PRIVATE opensu::launch lucent::lucent nlohmann_json::nlohmann_json)
if(ANDROID)
    target_sources(opensu_update PRIVATE package_installer_android.cpp os_image_none.cpp
        service_menu_none.cpp)
    target_link_libraries(opensu_update PRIVATE opensu::android)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(opensu_update PRIVATE package_installer_linux.cpp versioned_install.cpp
        os_image_systemd.cpp service_menu_linux.cpp)
else()
    target_sources(opensu_update PRIVATE package_installer_none.cpp os_image_none.cpp
        service_menu_none.cpp)
endif()
target_compile_features(opensu_update PUBLIC cxx_std_20)
opensu_warnings(opensu_update)
