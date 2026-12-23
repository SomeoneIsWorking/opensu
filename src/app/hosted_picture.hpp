// hosted_picture — the stage's picture inside the shell's window: the stage's PipeWire stream left
// in Gamescope's DMA-BUFs and drawn into RGBA on the GPU, for the shell to draw under its UI while
// a game runs there (docs/plans/opensu-hosts-game-view.md). The stage's frames come with
// jitter, two at times between the shell's presents, so each is drawn once and in order, at most
// `waiting` held back; only a frame beyond that is never drawn. At its end it logs how the frames
// came: how many arrived for each present, how many were never drawn, and how old each was when
// drawn, from PipeWire handing it over to the draw.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>

#include <SDL3/SDL_gpu.h>

#include "gpu2d/imported_picture.hpp"
#include "gpu2d/texture.hpp"
#include "lucent/count_histogram.h"
#include "stream/stage_capture.hpp"

namespace opensu::app {

class HostedPicture {
  public:
    /// Draws `stage`'s frames, which outlives this, onto `device`, which samples DMA-BUFs; `came`
    /// is called on the stage's thread as each frame comes. Throws
    /// std::runtime_error when the stage cannot be captured, gpu2d::GpuError when the device cannot
    /// draw it.
    HostedPicture(SDL_GPUDevice& device, stream::StageCapture& stage, std::function<void()> came);
    HostedPicture(const HostedPicture&) = delete;
    HostedPicture& operator=(const HostedPicture&) = delete;
    HostedPicture(HostedPicture&&) = delete;
    HostedPicture& operator=(HostedPicture&&) = delete;
    /// Logs the run-end lines.
    ~HostedPicture();

    /// When the oldest frame waiting for `take` came, if one does. Any thread.
    [[nodiscard]] std::optional<std::chrono::steady_clock::time_point> cameAt() const;
    /// Draws the oldest frame waiting, if any, on the render thread. A frame the device cannot
    /// sample is that frame's failure: the last picture stays and the next frame is tried, said
    /// once a run of them starts and ends.
    void take();
    /// The picture to show, nothing before the first.
    [[nodiscard]] std::optional<gpu2d::TextureView> view() const;
    /// Counts the pictures shown.
    [[nodiscard]] std::uint64_t revision() const noexcept {
        return revision_;
    }

    /// Frames held for the next presents beyond the one drawn: one covers two arriving between
    /// presents, and with the one drawn leaves Gamescope two of its four buffers.
    static constexpr std::size_t waiting = 1;

  private:
    struct Pending {
        gpu2d::ImportedYcbcr frame;
        /// When PipeWire handed it over.
        std::uint64_t capturedUs;
        std::chrono::steady_clock::time_point cameAt;
    };

    gpu2d::ImportedPicture picture_;
    mutable std::mutex mutex_;
    /// Oldest first.
    std::deque<Pending> pending_;
    /// Frames come and frames given back undrawn since the last draw.
    std::uint64_t arrived_{0};
    std::uint64_t skipped_{0};
    std::uint64_t revision_{0};
    std::function<void()> came_;
    /// Frames in a row the device could not sample, the run under way.
    std::uint64_t failed_{0};
    lucent::perf::CountHistogram arrivals_;
    lucent::perf::CountHistogram dropped_;
    lucent::perf::CountHistogram ageUs_;
    /// Last, so its thread stops before the rest goes.
    stream::StageCapture::Subscription capture_;
};

} // namespace opensu::app
