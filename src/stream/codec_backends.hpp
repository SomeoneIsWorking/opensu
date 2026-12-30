// codec_backends — the two ways `video_codec` codes, each built where it can be: PyroWave
// (`pyrowave_codec.cpp`, else `pyrowave_codec_none.cpp`) and the hardware codecs through VA-API
// (`hardware_codec_vaapi.cpp`), MediaCodec on Android (`hardware_codec_mediacodec.cpp`) and
// VideoToolbox on macOS
// (`hardware_codec_videotoolbox.cpp`), which only decode, else `hardware_codec_none.cpp`. Only
// `video_codec.cpp` and the coder's process (`video_coder.hpp`) call them.
#pragma once

#include <memory>

#include "video_codec.hpp"

namespace opensu::stream::backend {

/// Whether this openSU is built with PyroWave.
[[nodiscard]] bool pyroWaveBuilt() noexcept;
/// Whether this machine's GPU can make a PyroWave decoder; it tries one.
[[nodiscard]] bool pyroWaveDecodes();
/// Each throws `std::runtime_error` saying why it cannot open.
[[nodiscard]] std::unique_ptr<VideoEncoder> openPyroWaveEncoder();
[[nodiscard]] std::unique_ptr<VideoDecoder> openPyroWaveDecoder();

/// The hardware codecs this platform encodes and decodes here.
[[nodiscard]] VideoCodecs hardwareEncoders();
[[nodiscard]] VideoCodecs hardwareDecoders();
/// Each throws `std::runtime_error` saying why it cannot open.
[[nodiscard]] std::unique_ptr<VideoEncoder> openHardwareEncoder(VideoCodec codec);
[[nodiscard]] std::unique_ptr<VideoDecoder> openHardwareDecoder(VideoCodec codec);
/// `frame` in a surface of the hardware encoder's GPU, as a DMA-BUF (`gpuPicture`); throws
/// `std::runtime_error` where none encodes.
[[nodiscard]] gpu2d::ImportedYcbcr uploadPicture(const CapturedFrame& frame);

} // namespace opensu::stream::backend
