# openSU's own updates: the release a newer build comes from, its download, and the system's
# installer that puts it in place, Android's alone so far.
add_library(opensu_update STATIC release_version.cpp self_update.cpp)
add_library(opensu::update ALIAS opensu_update)
target_include_directories(opensu_update PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(opensu_update PUBLIC opensu::library opensu::net PRIVATE lucent::lucent)
if(ANDROID)
    target_sources(opensu_update PRIVATE package_installer_android.cpp)
    target_link_libraries(opensu_update PRIVATE opensu::android)
else()
    target_sources(opensu_update PRIVATE package_installer_none.cpp)
endif()
target_compile_features(opensu_update PUBLIC cxx_std_20)
opensu_warnings(opensu_update)
