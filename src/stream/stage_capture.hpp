// stage_capture — the stage's picture for everything in this process that shows or sends it: the
// shell's own picture of the stage and remote play's host. Each takes a subscription; one that
// needs frames of a given size asks it through its subscription.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>

#include "gpu2d/dmabuf_picture.hpp"
#include "screen_capture.hpp"

namespace paintedwall::stream {

class StageCapture {
  public:
    /// What a subscriber takes each frame in, on the capture's thread; one of the two is set.
    struct Subscriber {
        /// The frame's planes, readable only during the call.
        std::function<void(const CapturedFrame&)> frame;
        /// The frame left in Gamescope's DMA-BUF, given back once its `owner` is let go, from any
        /// thread.
        std::function<void(gpu2d::DmabufYcbcr picture, std::uint64_t capturedUs)> picture;
    };

    /// A subscriber's frames, until it is let go; no call reaches the subscriber after that.
    class Subscription {
      public:
        Subscription(const Subscription&) = delete;
        Subscription& operator=(const Subscription&) = delete;
        Subscription(Subscription&&) = delete;
        Subscription& operator=(Subscription&&) = delete;
        ~Subscription() = default;

        /// Frames of `size`'s shape from now on (`ScreenCapture::fit`); throws
        /// `std::runtime_error` when the capture cannot follow.
        void fit(PictureSize size);

      private:
        friend class StageCapture;
        explicit Subscription(std::unique_ptr<ScreenCapture> capture);

        std::unique_ptr<ScreenCapture> capture_;
    };

    /// The stage whose Gamescope's Wayland socket is `gamescopeSocket`; nothing is captured until
    /// a subscriber comes.
    explicit StageCapture(std::filesystem::path gamescopeSocket);

    /// Frames for `subscriber` from now on; throws `std::runtime_error` when the stage cannot be
    /// captured.
    [[nodiscard]] Subscription subscribe(Subscriber subscriber);

  private:
    std::filesystem::path gamescopeSocket_;
};

} // namespace paintedwall::stream
