if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

add_executable(television_test television_test.cpp)
target_link_libraries(television_test PRIVATE opensu::tv opensu::display OpenSSL::SSL OpenSSL::Crypto)
opensu_warnings(television_test)
add_test(NAME television COMMAND television_test)
