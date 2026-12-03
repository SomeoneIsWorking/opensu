// hosted_picture — the stage's picture inside the shell's window: the stage's PipeWire stream left
// in Gamescope's DMA-BUFs and drawn into RGBA on the GPU, newest frame only, for the shell to draw
// under its UI while a game runs there (docs/plans/painted-wall-hosts-game-view.md). At its end it
// logs how the frames came: how many arrived for each present (0 shows one again, 2 or more drop
// some) and how old each new one was when drawn, from PipeWire handing it over to the draw.
#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>

#include <SDL3/SDL_gpu.h>

#include "gpu2d/dmabuf_picture.hpp"
#include "gpu2d/texture.hpp"
#include "lucent/count_histogram.h"
#include "stream/screen_capture.hpp"

namespace paintedwall::app {

class HostedPicture {
  public:
    /// Captures the stage whose Wayland socket is `stageSocket` onto `device`, which samples
    /// DMA-BUFs. Throws std::runtime_error when the stream cannot be reached, gpu2d::GpuError when
    /// the device cannot draw it.
    HostedPicture(SDL_GPUDevice& device, const std::filesystem::path& stageSocket);
    HostedPicture(const HostedPicture&) = delete;
    HostedPicture& operator=(const HostedPicture&) = delete;
    HostedPicture(HostedPicture&&) = delete;
    HostedPicture& operator=(HostedPicture&&) = delete;
    /// Logs the run-end lines.
    ~HostedPicture();

    /// Draws the newest frame when one came since, on the render thread; the picture to show,
    /// nothing before the first. Throws gpu2d::GpuError when the device cannot sample the frame.
    [[nodiscard]] std::optional<gpu2d::TextureView> view();

  private:
    gpu2d::DmabufPicture picture_;
    std::mutex mutex_;
    std::optional<gpu2d::DmabufYcbcr> newest_;
    /// Frames come since the last draw, and when the newest was handed over.
    std::uint64_t arrived_{0};
    std::uint64_t newestUs_{0};
    /// When the frame drawn now was handed over; 0 before the first.
    std::uint64_t shownUs_{0};
    lucent::perf::CountHistogram arrivals_;
    /// Frames replaced by a newer one before any present drew them.
    lucent::perf::CountHistogram dropped_;
    lucent::perf::CountHistogram ageUs_;
    /// Last, so its thread stops before the rest goes.
    stream::ScreenCapture capture_;
};

} // namespace paintedwall::app
