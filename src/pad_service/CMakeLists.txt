# opensu-pads: openSU's pad service, which serves every program calibrated virtual pads of the
# controllers, for opensu-os. Linux's alone.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
    add_executable(opensu-pads main.cpp)
    target_include_directories(opensu-pads PRIVATE "${CMAKE_SOURCE_DIR}/src")
    target_link_libraries(opensu-pads PRIVATE opensu::pad opensu::config
        opensu::pad_calibration_setting lucent::lucent)
    opensu_warnings(opensu-pads)
    set_target_properties(opensu-pads PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src")
    install(TARGETS opensu-pads RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
