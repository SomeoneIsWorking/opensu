// sdl_runner_window — the runner's own SDL window: its events, and a Vulkan surface where it is
// shown. Hidden, it is unmapped and carries the events of a test run.
#pragma once

#include <SDL3/SDL_video.h>

#include "display/scale.hpp"
#include "runner_window.hpp"

namespace paintedwall::retro {

class SdlRunnerWindow final : public RunnerWindow {
  public:
    struct Options {
        bool hidden{false};
        bool fullscreen{false};
        int width{1280};
        int height{800};
        /// Where the display's pixels per dp come from.
        display::ScaleSource scale;
    };

    /// Opens it; throws std::runtime_error when SDL's video or the window cannot start.
    explicit SdlRunnerWindow(const Options& options);
    ~SdlRunnerWindow() override;

    [[nodiscard]] std::span<const char* const> surfaceExtensions() const override;
    [[nodiscard]] VkSurfaceKHR paintedWallrface(VkInstance instance) override;
    [[nodiscard]] VkSurfaceKHR makeSurface(VkInstance instance) override;
    void destroySurface(VkInstance instance, VkSurfaceKHR surface) override;

    [[nodiscard]] WindowInput poll() override;
    [[nodiscard]] bool hasSurface() const override;
    [[nodiscard]] VkExtent2D pixels() const override;
    [[nodiscard]] std::chrono::nanoseconds refresh() const override;
    void resize(unsigned width, unsigned height) override;
    [[nodiscard]] touch::WindowSurface surface(unsigned width, unsigned height) const override;
    void inject(const touch::Finger& finger) override;

  private:
    bool hidden_;
    mutable display::DisplayScale scale_;
    SDL_Window* window_{nullptr};
};

} // namespace paintedwall::retro
