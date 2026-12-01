# Netplay whichever core plays: a session's players, frames, input and end (`session`) over a
# transport (`transport`): sealed UDP (`udp_transport`).
add_library(paintedwall_netplay STATIC session.cpp state_sync.cpp udp_transport.cpp)
add_library(paintedwall::netplay ALIAS paintedwall_netplay)
target_include_directories(paintedwall_netplay PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_netplay PUBLIC paintedwall::datagram
    PRIVATE paintedwall::fileio paintedwall::secrets lucent::lucent)
target_compile_features(paintedwall_netplay PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_netplay)
