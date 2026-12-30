add_executable(stream_test stream_test.cpp)
target_link_libraries(stream_test PRIVATE opensu::stream)
target_compile_definitions(stream_test PRIVATE
    OPENSU_CODED_PICTURE="${CMAKE_CURRENT_SOURCE_DIR}/coded_picture.bin")
opensu_warnings(stream_test)
add_test(NAME stream COMMAND stream_test)
# PyroWave codes on 16-lane subgroups or wider; lavapipe's lanes follow llvmpipe's vector width.
set_tests_properties(stream PROPERTIES ENVIRONMENT "LP_NATIVE_VECTOR_WIDTH=512")

add_executable(player_watch_test player_watch_test.cpp)
target_link_libraries(player_watch_test PRIVATE opensu::stream)
opensu_warnings(player_watch_test)
add_test(NAME player_watch COMMAND player_watch_test)

add_executable(decoded_picture_test decoded_picture_test.cpp)
target_link_libraries(decoded_picture_test PRIVATE opensu::stream gpu2d::render)
target_compile_definitions(decoded_picture_test PRIVATE
    OPENSU_CODED_PICTURES="${CMAKE_CURRENT_SOURCE_DIR}/coded_picture")
opensu_warnings(decoded_picture_test)
add_test(NAME decoded_picture COMMAND decoded_picture_test)
set_tests_properties(decoded_picture PROPERTIES SKIP_RETURN_CODE 77)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(stage_frames stage_frames.cpp)
    target_link_libraries(stage_frames PRIVATE opensu::stream)
    opensu_warnings(stage_frames)
endif()
