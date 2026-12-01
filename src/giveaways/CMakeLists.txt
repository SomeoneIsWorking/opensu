add_library(paintedwall_giveaways STATIC
    offer.cpp
    epic_offers.cpp
    gog_offers.cpp
    steam_offers.cpp
    offer_feed.cpp
    giveaway_board.cpp
    offer_list.cpp
)
add_library(paintedwall::giveaways ALIAS paintedwall_giveaways)
target_link_libraries(paintedwall_giveaways PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(paintedwall_giveaways PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_giveaways
    PUBLIC paintedwall::library paintedwall::net
    PRIVATE paintedwall::clock paintedwall::fileio lucent::lucent Threads::Threads
)
target_compile_features(paintedwall_giveaways PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_giveaways)
