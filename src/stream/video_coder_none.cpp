#include "video_coder.hpp"

#include "codec_backends.hpp"
#include "lucent/log.h"

namespace opensu::stream {

std::unique_ptr<VideoEncoder> openCoderProcess(VideoCodec codec) {
    return backend::openHardwareEncoder(codec);
}

int runVideoCoder(std::string_view codec) {
    lucent::error("video", "no hardware codec codes {} here", codec);
    return 1;
}

} // namespace opensu::stream
