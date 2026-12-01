add_executable(giveaways_test giveaways_test.cpp)
target_link_libraries(giveaways_test PRIVATE paintedwall::giveaways paintedwall::clock)
target_compile_definitions(giveaways_test PRIVATE
    PAINTEDWALL_GIVEAWAY_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
paintedwall_warnings(giveaways_test)
add_test(NAME giveaways COMMAND giveaways_test)
