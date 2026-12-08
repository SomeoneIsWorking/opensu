// dmabuf_plane — one plane of a picture in a DMA-BUF, as the generator imports or exports it.
#pragma once

#include <cstdint>

namespace paintedwall::frame_gen {

/// One plane of a picture in a DMA-BUF; the fd is borrowed.
struct DmabufPlane {
    int fd{-1};
    std::uint64_t offset{0};
    std::uint64_t pitch{0};
    std::uint64_t modifier{0};
};

} // namespace paintedwall::frame_gen
