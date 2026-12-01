# paintedwall-retro, the built-in libretro runner: one core per process, an SDL window drawn with Vulkan.

# Where the runner keeps a game's saves and the resume state's format, which the shell reads too.
add_library(paintedwall_retro_saves STATIC save_paths.cpp resume_file.cpp lrps2_card.cpp)
add_library(paintedwall::retro_saves ALIAS paintedwall_retro_saves)
target_include_directories(paintedwall_retro_saves PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(paintedwall_retro_saves PRIVATE nlohmann_json::nlohmann_json paintedwall::fileio paintedwall::zip lucent::lucent)
target_compile_features(paintedwall_retro_saves PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_retro_saves)

add_library(paintedwall_retro STATIC
    core.cpp core_environment.cpp core_options.cpp video_frame.cpp audio_sink.cpp
    audio_output.cpp joypad.cpp save_memory.cpp save_ram_fit.cpp vulkan_device.cpp frame_filter.cpp
    shared_library.cpp librashader_library.cpp shader_chain.cpp shader_scale.cpp gpu_timer.cpp
    reduced_output.cpp streamed_texture.cpp fullscreen_pipeline.cpp frame_compositor.cpp frame_art.cpp sdl_runner_window.cpp presenter.cpp hardware_render.cpp
    save_state.cpp resume_state.cpp control_server.cpp control_commands.cpp overlay_pass.cpp frame_stages.cpp
    netplay_link.cpp arcade_cabinet.cpp runner_touch.cpp screen_turn.cpp runner_app.cpp)
gpu2d_compile_shaders(paintedwall_retro shaders/frame.vert shaders/frame.frag shaders/sharp_bilinear.frag
    shaders/crt_lottes.frag shaders/sampled.frag)
add_library(paintedwall::retro ALIAS paintedwall_retro)
target_link_libraries(paintedwall_retro PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(paintedwall_retro
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(paintedwall_retro
    PUBLIC paintedwall::retro_saves paintedwall::libretro_header paintedwall::librashader_header paintedwall::pad paintedwall::command paintedwall::fileio paintedwall::setting_layers paintedwall::netplay lucent::lucent
           PkgConfig::SDL3 paintedwall::vulkan paintedwall::touch paintedwall::input paintedwall::display
    PRIVATE gpu2d::image paintedwall::zip paintedwall::secrets)
# Where the shell cannot draw over the runner (Android), Guide and Back bring the shell's Activity
# forward and the runner draws its own touch controls.
if(ANDROID)
    target_sources(paintedwall_retro PRIVATE shell_handoff_android.cpp hosted_runner_window_android.cpp)
    target_compile_definitions(paintedwall_retro PRIVATE VK_USE_PLATFORM_ANDROID_KHR)
    target_link_libraries(paintedwall_retro PRIVATE paintedwall::android android)
else()
    target_sources(paintedwall_retro PRIVATE shell_handoff_none.cpp hosted_runner_window_none.cpp)
endif()
# Painted Wall's own frame generation on a Vulkan device of its own where frame_gen is built.
if(TARGET paintedwall::frame_gen)
    target_sources(paintedwall_retro PRIVATE frame_generation_vulkan.cpp)
    target_link_libraries(paintedwall_retro PRIVATE paintedwall::frame_gen)
else()
    target_sources(paintedwall_retro PRIVATE frame_generation_none.cpp)
endif()
target_compile_features(paintedwall_retro PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_retro)

# On Android the runner is libpaintedwall-retro.so, which `:retro` loads, in its Activity or Service.
if(ANDROID)
    add_library(paintedwall-retro SHARED main.cpp)
else()
    add_executable(paintedwall-retro main.cpp)
endif()
target_link_libraries(paintedwall-retro PRIVATE paintedwall::retro paintedwall::config lucent::lucent)
paintedwall_warnings(paintedwall-retro)
paintedwall_windowed(paintedwall-retro)
# Beside paintedwall, in the build tree as installed, where the shell looks for it.
set_target_properties(paintedwall-retro PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src")
# The librashader it loads for a shader preset, staged where `Config::librashader` looks.
if(TARGET paintedwall_librashader)
    add_dependencies(paintedwall-retro paintedwall_librashader)
endif()
install(TARGETS paintedwall-retro RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}")
