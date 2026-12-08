# Frame generation on a Vulkan device of its own (docs/plans/remote-frame-generation.md): the
# device, images and buffers (`generator_gpu`), the GPU time of their work (`gpu_spans`), the pieces
# of their compute passes (`compute_pass`) and the generators behind one interface (`interpolator`):
# the Gamescope fork's Lossless generator and Painted Wall's own (`flow`, shaders/flow_*.comp), either run
# on frames scaled up nearest (`scaled_interpolator`, shaders/scale_*.comp), and frames arriving in
# CPU RGBA or a hardware decoder's NV12 DMA-BUFs (`nv12_input`, shaders/nv12_rgba.comp) paced through them (`paced_frames`), their generated frames read back or exported as DMA-BUFs (`exported_image`), for the ready time their first generated frame needs
# (`ready_need`, measured by `ready_watch`); `paintedwall-framegen-pairs` runs them on PNG frames for
# tools/framegen_quality. Linux and Android, where framegen is built.
add_library(paintedwall_frame_gen STATIC generator_gpu.cpp gpu_spans.cpp compute_pass.cpp
    lossless_interpolator.cpp flow_interpolator.cpp scaled_interpolator.cpp paced_frames.cpp
    ready_need.cpp ready_watch.cpp nv12_input.cpp exported_image.cpp)
gpu2d_compile_shaders(paintedwall_frame_gen shaders/flow_take.comp shaders/flow_reduce.comp
    shaders/flow_search.comp shaders/flow_choose.comp shaders/flow_make.comp shaders/scale_up.comp
    shaders/scale_down.comp shaders/nv12_rgba.comp)
add_library(paintedwall::frame_gen ALIAS paintedwall_frame_gen)
target_include_directories(paintedwall_frame_gen PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_frame_gen PUBLIC framegen::framegen paintedwall::vulkan paintedwall::settings
    paintedwall::fileio lucent::lucent)
target_compile_features(paintedwall_frame_gen PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_frame_gen)

# tools/framegen_quality's generator: the frames a lower rate leaves out, made from PNG frames.
add_executable(paintedwall-framegen-pairs pairs_main.cpp)
target_link_libraries(paintedwall-framegen-pairs PRIVATE paintedwall::frame_gen paintedwall::fileio paintedwall::config
    paintedwall::library gpu2d::image lucent::lucent)
paintedwall_warnings(paintedwall-framegen-pairs)
