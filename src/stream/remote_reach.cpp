#include "remote_reach.hpp"

#include "stage_capture.hpp"
#include "video_codec.hpp"

namespace paintedwall::stream {

std::string hostingMissing() {
    return StageLink::missing();
}

std::string playingMissing() {
    return decoderMissing();
}

} // namespace paintedwall::stream
