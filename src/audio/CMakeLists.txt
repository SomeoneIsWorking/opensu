# The UI sounds' model: which files and the repeat rule, and live sound's pacing. Pure, so tests
# link it alone.
add_library(paintedwall_audio_model STATIC effect.cpp debounce.cpp volume_backend.cpp system_volume.cpp
    live_pacing.cpp)
add_library(paintedwall::audio_model ALIAS paintedwall_audio_model)
target_link_libraries(paintedwall_audio_model PRIVATE nlohmann_json::nlohmann_json lucent::lucent)
target_include_directories(paintedwall_audio_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(paintedwall_audio_model PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_audio_model)

# The UI sounds on SDL audio streams, WAV through SDL and OGG through libvorbisfile, and live sound
# and a looped clip on the same device.
add_library(paintedwall_audio STATIC sound_clip.cpp sdl_sound_player.cpp live_sound.cpp sound_loop.cpp)
add_library(paintedwall::audio ALIAS paintedwall_audio)
target_include_directories(paintedwall_audio PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_audio
    PUBLIC paintedwall::audio_model PkgConfig::SDL3
    PRIVATE PkgConfig::VORBISFILE lucent::lucent)
target_compile_features(paintedwall_audio PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_audio)
if(ANDROID)
    target_sources(paintedwall_audio PRIVATE audio_manager_volume.cpp)
    target_link_libraries(paintedwall_audio PRIVATE paintedwall::android)
endif()
