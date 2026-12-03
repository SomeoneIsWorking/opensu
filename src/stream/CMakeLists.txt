# Remote play's sessions: the host's and the guest's ends of a stream of sealed UDP datagrams
# (`packet_seal`, `stream_wire`) and the link they measure (`link_rate`; `link_cap`, a test run's
# slow link); what the host's Gamescope shows (`screen_capture`, PipeWire) coded with PyroWave or a
# hardware codec through VA-API (`video_codec`); the game's sound from a sink of its own
# (`game_sound`) coded with Opus (`audio_codec`); and the guest's pad, keys and pointer played into
# the game (`host_input`, its keys and pointer through `screen_input`) with its pointer held when
# the game hides its cursor (`game_window`).
# Linux builds all of it; Windows, macOS and Android build the guest's end,
# and their host's parts refuse (`remote_reach` says so to the owners that offer it).
# Sealed datagrams on a UDP socket, apart so the runner's netplay takes them without the rest.
add_library(paintedwall_datagram STATIC packet_seal.cpp udp_address.cpp)
add_library(paintedwall::datagram ALIAS paintedwall_datagram)
target_include_directories(paintedwall_datagram PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_datagram PRIVATE paintedwall::secrets paintedwall::fileio lucent::lucent)
target_compile_features(paintedwall_datagram PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_datagram)
if(WIN32)
    target_sources(paintedwall_datagram PRIVATE udp_socket_winsock.cpp)
    target_link_libraries(paintedwall_datagram PRIVATE ws2_32)
else()
    target_sources(paintedwall_datagram PRIVATE udp_socket_posix.cpp)
endif()

# How a stream goes for its player, apart so the shell's painters take it without the codecs.
add_library(paintedwall_stream_meter STATIC stream_meter.cpp)
add_library(paintedwall::stream_meter ALIAS paintedwall_stream_meter)
target_include_directories(paintedwall_stream_meter PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(paintedwall_stream_meter PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_stream_meter)

add_library(paintedwall_stream STATIC stream_wire.cpp link_rate.cpp link_cap.cpp token_bucket.cpp
    host_stream.cpp audience.cpp guest_stream.cpp remote_reach.cpp video_codec.cpp picture_colour.cpp
    frame_parity.cpp predicted_frames.cpp guest_fit.cpp frame_pace.cpp playout_delay.cpp host_video.cpp guest_video.cpp host_audio.cpp guest_audio.cpp)
add_library(paintedwall::stream ALIAS paintedwall_stream)
target_include_directories(paintedwall_stream PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_stream
    PUBLIC paintedwall::datagram paintedwall::stream_meter paintedwall::lan paintedwall::pad lucent::lucent gpu2d::render
    PRIVATE paintedwall::secrets paintedwall::clock)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    pkg_check_modules(PIPEWIRE IMPORTED_TARGET libpipewire-0.3)
    if(NOT PIPEWIRE_FOUND)
        paintedwall_missing_package("Painted Wall needs libpipewire 0.3 to capture the screen remote play streams"
            FEDORA pipewire-devel DEBIAN libpipewire-0.3-dev)
    endif()
    find_package(X11 REQUIRED)
    if(NOT X11_Xfixes_FOUND)
        paintedwall_missing_package("Painted Wall needs libXfixes to see when a remote game hides its cursor"
            FEDORA libXfixes-devel DEBIAN libxfixes-dev)
    endif()
    target_sources(paintedwall_stream PRIVATE pipewire_session.cpp screen_capture_pipewire.cpp
        game_sound_pipewire.cpp host_input.cpp screen_input.cpp game_window_x11.cpp)
    target_link_libraries(paintedwall_stream PRIVATE PkgConfig::PIPEWIRE paintedwall::session
        X11::X11 X11::Xfixes)
else()
    target_sources(paintedwall_stream PRIVATE screen_capture_none.cpp game_sound_none.cpp
        host_input_none.cpp screen_input_none.cpp game_window_none.cpp)
endif()
# Opus from the system, from vcpkg, or on Android from the shared third-party prefix.
target_sources(paintedwall_stream PRIVATE audio_codec_opus.cpp)
if(ANDROID)
    target_sources(paintedwall_stream PRIVATE link_hold_android.cpp)
    target_link_libraries(paintedwall_stream PRIVATE paintedwall::opus paintedwall::android)
else()
    target_sources(paintedwall_stream PRIVATE link_hold_none.cpp)
    pkg_check_modules(OPUS IMPORTED_TARGET opus)
    if(NOT OPUS_FOUND)
        paintedwall_missing_package("Painted Wall needs libopus to carry a game's sound to a remote player"
            FEDORA opus-devel DEBIAN libopus-dev)
    endif()
    target_link_libraries(paintedwall_stream PRIVATE PkgConfig::OPUS)
endif()
# The hardware codecs come from the system's libavcodec, whose library version differs between
# distributions, so a package built on one and run on another builds without them.
option(PAINTEDWALL_BUILD_VAAPI
    "Code remote play's video in hardware through the system's libavcodec and VA-API when the link \
is too slow for PyroWave. OFF builds remote play with PyroWave alone" ON)
if(PAINTEDWALL_BUILD_VAAPI AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    pkg_check_modules(AVCODEC IMPORTED_TARGET libavcodec libavutil libva)
    if(NOT AVCODEC_FOUND)
        paintedwall_missing_package("Painted Wall needs libavcodec and libva for remote play's hardware video codecs"
            FEDORA "libavcodec-free-devel libavutil-free-devel libva-devel"
            DEBIAN "libavcodec-dev libavutil-dev libva-dev"
            OTHERWISE "configure with -DPAINTEDWALL_BUILD_VAAPI=OFF")
    endif()
    target_sources(paintedwall_stream PRIVATE hardware_codec_vaapi.cpp)
    target_link_libraries(paintedwall_stream PRIVATE PkgConfig::AVCODEC)
elseif(ANDROID)
    target_sources(paintedwall_stream PRIVATE hardware_codec_mediacodec.cpp)
    target_link_libraries(paintedwall_stream PRIVATE mediandk)
elseif(APPLE)
    target_sources(paintedwall_stream PRIVATE hardware_codec_videotoolbox.cpp)
    target_link_libraries(paintedwall_stream PRIVATE "-framework VideoToolbox" "-framework CoreMedia"
        "-framework CoreVideo" "-framework CoreFoundation")
else()
    target_sources(paintedwall_stream PRIVATE hardware_codec_none.cpp)
endif()
if(TARGET paintedwall::pyrowave)
    target_sources(paintedwall_stream PRIVATE pyrowave_codec.cpp)
    target_link_libraries(paintedwall_stream PRIVATE paintedwall::pyrowave paintedwall::vulkan)
    add_dependencies(paintedwall_stream paintedwall_pyrowave)
else()
    target_sources(paintedwall_stream PRIVATE pyrowave_codec_none.cpp)
endif()
target_compile_features(paintedwall_stream PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_stream)
