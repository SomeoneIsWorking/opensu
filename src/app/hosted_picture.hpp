// hosted_picture — the stage's picture inside the shell's window: the stage's PipeWire stream left
// in Gamescope's DMA-BUFs and drawn into RGBA on the GPU, newest frame only, for the shell to draw
// under its UI while a game runs there (docs/plans/painted-wall-hosts-game-view.md).
#pragma once

#include <filesystem>
#include <mutex>
#include <optional>

#include <SDL3/SDL_gpu.h>

#include "gpu2d/dmabuf_picture.hpp"
#include "gpu2d/texture.hpp"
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
    ~HostedPicture() = default;

    /// Draws the newest frame when one came since, on the render thread; the picture to show,
    /// nothing before the first. Throws gpu2d::GpuError when the device cannot sample the frame.
    [[nodiscard]] std::optional<gpu2d::TextureView> view();

  private:
    gpu2d::DmabufPicture picture_;
    std::mutex mutex_;
    std::optional<gpu2d::DmabufYcbcr> newest_;
    /// Last, so its thread stops before the rest goes.
    stream::ScreenCapture capture_;
};

} // namespace paintedwall::app
