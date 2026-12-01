#include <stdexcept>
#include <string>

#include "codec_backends.hpp"

namespace paintedwall::stream::backend {

VideoCodecs hardwareEncoders() {
    return 0;
}

VideoCodecs hardwareDecoders() {
    return 0;
}

std::unique_ptr<VideoEncoder> openHardwareEncoder(VideoCodec codec) {
    throw std::runtime_error{"this Painted Wall is built without VA-API, so it codes no " +
                             std::string{nameOf(codec)}};
}

std::unique_ptr<VideoDecoder> openHardwareDecoder(VideoCodec codec) {
    throw std::runtime_error{"this Painted Wall is built without VA-API, so it decodes no " +
                             std::string{nameOf(codec)}};
}

} // namespace paintedwall::stream::backend
