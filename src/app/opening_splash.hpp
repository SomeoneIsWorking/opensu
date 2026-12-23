// opening_splash — the login session's first frames: the boot splash over the shell, its ring still
// moving, until the shell has its tiles, then faded out, so openSU OS's splash turns into the home
// screen without a cut. The pictures are the OS's Plymouth theme (`theme`); where there is none,
// nothing is drawn.
#pragma once

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "gpu2d/canvas.hpp"
#include "gpu2d/texture.hpp"

namespace opensu::app {

/// What of the splash each drawn frame shows.
class OpeningFade {
  public:
    using Clock = std::chrono::steady_clock;

    static constexpr std::chrono::milliseconds length{400};
    /// The most one frame moves the fade on: a slow frame does not skip it.
    static constexpr std::chrono::milliseconds longestStep{33};
    /// The longest a shell that is not ready is waited for.
    static constexpr std::chrono::seconds longestHold{3};

    /// The splash's opacity in the frame drawn at `now`: 1 until the shell is `ready` or was waited
    /// for long enough, then less with each frame, 0 once it is over.
    [[nodiscard]] float next(Clock::time_point now, bool ready) noexcept;
    /// How long the splash has been up.
    [[nodiscard]] Clock::duration up() const noexcept {
        return started_ ? last_ - *started_ : Clock::duration{0};
    }
    [[nodiscard]] bool over() const noexcept {
        return passed_ >= length;
    }

  private:
    std::optional<Clock::time_point> started_;
    Clock::time_point last_;
    bool fading_{false};
    Clock::duration passed_{0};
};

class OpeningSplash {
  public:
    /// openSU OS's Plymouth theme (opensu-os `look/splash.py`).
    static constexpr const char* theme = "/usr/share/plymouth/themes/opensu-os";

    /// The splash of the theme in `folder`; null without one, or with one that cannot be read.
    [[nodiscard]] static std::unique_ptr<OpeningSplash> open(SDL_GPUDevice& device,
                                                             const std::filesystem::path& folder);

    /// `frames`, one size and at least one, play through every two seconds on `ground`.
    OpeningSplash(gpu2d::Texture ground, std::vector<gpu2d::Texture> frames) noexcept
        : ground_{std::move(ground)}, frames_{std::move(frames)} {
    }

    /// Over what the pass into `target` holds, pixel for pixel where Plymouth drew it.
    void draw(gpu2d::Canvas& canvas, const gpu2d::Surface& target,
              OpeningFade::Clock::time_point now, bool ready);
    [[nodiscard]] bool over() const noexcept {
        return fade_.over();
    }

  private:
    gpu2d::Texture ground_;
    std::vector<gpu2d::Texture> frames_;
    OpeningFade fade_;
};

} // namespace opensu::app
