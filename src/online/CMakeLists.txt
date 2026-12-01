# Two people playing over the internet with no server: Lucent's `lucent::online` takes a code to an
# authenticated path (`p2p::Connector`), and `meeting` agrees on a game over it; `zero_tier` keeps
# the embedded ZeroTier node (`lucent::zerotier`) it may also dial over. The shell's alone:
# the game runs over `netplay::UdpTransport`.
if(PAINTEDWALL_BUILD_ZEROTIER)
    add_library(paintedwall_online STATIC lobbies.cpp meeting.cpp zero_tier.cpp)
else()
    add_library(paintedwall_online STATIC lobbies.cpp meeting.cpp zero_tier_none.cpp)
endif()
add_library(paintedwall::online ALIAS paintedwall_online)
target_include_directories(paintedwall_online PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_online
    PUBLIC paintedwall::lan lucent::online
    PRIVATE paintedwall::fileio)
if(PAINTEDWALL_BUILD_ZEROTIER)
    target_link_libraries(paintedwall_online PRIVATE lucent::zerotier)
endif()
target_compile_features(paintedwall_online PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_online)
