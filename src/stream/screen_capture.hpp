// screen_capture — what a Gamescope of Painted Wall's shows, frame by frame, from that Gamescope's
// PipeWire stream (the node its process owns, found through the peer of its Wayland socket): NV12,
// BT.709 full range, in shared memory or left in Gamescope's DMA-BUFs, at the size Gamescope
// composes or, once asked for less, scaled down by Gamescope on the GPU to fit that size.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>

#include "gpu2d/dmabuf_picture.hpp"

namespace paintedwall::stream {

/// A picture's width and height in pixels; zero for none.
struct PictureSize {
    int width{0};
    int height{0};

    bool operator==(const PictureSize&) const = default;
};

/// One frame as Gamescope composed it: the luma plane, then the interleaved chroma plane at half
/// the size each way, both rows `stride` bytes apart.
struct CapturedFrame {
    int width{0};
    int height{0};
    std::size_t stride{0};
    std::span<const std::uint8_t> luma;
    std::span<const std::uint8_t> chroma;
    /// When it arrived, on `wire::nowMicros`'s clock.
    std::uint64_t capturedUs{0};
};

class ScreenCapture {
  public:
    struct Setup {
        /// Gamescope's Wayland socket, whose peer owns the stream.
        std::filesystem::path gamescopeSocket;
        /// Each frame, on the capture's thread; the planes are Gamescope's only during the call.
        std::function<void(const CapturedFrame&)> frame;
        /// When set, frames stay in Gamescope's DMA-BUFs and come here instead, on the capture's
        /// thread, with when they arrived; each one's buffer goes back to Gamescope once its
        /// `owner` is let go, from any thread.
        std::function<void(gpu2d::DmabufYcbcr picture, std::uint64_t capturedUs)> dmabuf;
    };

    /// Why this system has no stream to capture; empty where it has.
    [[nodiscard]] static std::string missing();

    /// Connects to the stream; throws `std::runtime_error` saying why it cannot.
    explicit ScreenCapture(Setup setup);
    ~ScreenCapture();
    ScreenCapture(const ScreenCapture&) = delete;
    ScreenCapture& operator=(const ScreenCapture&) = delete;
    ScreenCapture(ScreenCapture&&) = delete;
    ScreenCapture& operator=(ScreenCapture&&) = delete;

    /// Asks Gamescope for frames of `size`'s shape, whatever the screen's, the focused window
    /// fitted into them; no larger either way than the screen. Reconnects when the size is new;
    /// throws `std::runtime_error` when that fails.
    void fit(PictureSize size);

  private:
    class Stream;
    std::unique_ptr<Stream> stream_;
};

} // namespace paintedwall::stream
