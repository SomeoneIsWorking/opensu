// video_coder — a hardware encoder in a process of its own. A driver whose encoder hung ends the
// process it is in (radeonsi aborts on a lost context), so that process is never the shell: openSU
// starts itself with `--video-coder CODEC`, hands it each picture's DMA-BUFs over a socket and
// takes the coded packets back. Built where a hardware codec encodes (`video_coder_process.cpp`,
// VA-API); elsewhere `video_coder_none.cpp`.
#pragma once

#include <memory>
#include <string_view>

#include "video_codec.hpp"

namespace opensu::stream {

/// The argument, followed by the codec's name, that a program coding with `openCoderProcess` hands
/// to `runVideoCoder`: the coder is that program, started again.
inline constexpr std::string_view videoCoderCommand = "--video-coder";

/// An encoder for `codec` in a new process. A frame the coder has not finished in time comes back
/// without packets, and the next one coded is a key frame; `encodePicture` throws once the coder
/// ended, refused or stayed silent. Throws `std::runtime_error` when it cannot start.
[[nodiscard]] std::unique_ptr<VideoEncoder> openCoderProcess(VideoCodec codec);

/// The coder: codes with the codec called `codec` what comes over its stdin, a socket, until that
/// closes. The program's exit status.
[[nodiscard]] int runVideoCoder(std::string_view codec);

} // namespace opensu::stream
