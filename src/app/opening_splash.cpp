#include "opening_splash.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <string>
#include <system_error>

#include "gpu2d/image/decode.hpp"
#include "lucent/log.h"

namespace opensu::app {

namespace {

/// Plymouth's two-step plays its frames through in this time, however many there are.
constexpr std::chrono::seconds playedIn{2};

[[nodiscard]] std::optional<gpu2d::Texture> picture(SDL_GPUDevice& device,
                                                    const std::filesystem::path& file) {
    std::string error;
    const std::optional<gpu2d::image::Bitmap> read = gpu2d::image::decodeFile(file, error);
    if (!read) {
        lucent::warn("shell", "the boot splash's {} cannot be read: {}", file.string(), error);
        return std::nullopt;
    }
    return std::make_optional<gpu2d::Texture>(device, read->rgba, read->width, read->height,
                                              gpu2d::Filter::Nearest);
}

} // namespace

float OpeningFade::next(Clock::time_point now, bool ready) noexcept {
    if (!started_) {
        started_ = now;
        last_ = now;
    }
    if (fading_) {
        passed_ += std::min<Clock::duration>(now - last_, longestStep);
    }
    last_ = now;
    fading_ = fading_ || ready || up() >= longestHold;
    const float through = std::min(
        std::chrono::duration<float>(passed_) / std::chrono::duration<float>(length), 1.0F);
    return 1.0F - (through * through * (3.0F - (2.0F * through)));
}

std::unique_ptr<OpeningSplash> OpeningSplash::open(SDL_GPUDevice& device,
                                                   const std::filesystem::path& folder) {
    std::error_code absent;
    if (!std::filesystem::is_directory(folder, absent)) {
        return nullptr;
    }
    std::optional<gpu2d::Texture> ground = picture(device, folder / "ground.png");
    std::vector<gpu2d::Texture> frames;
    for (;;) {
        const std::filesystem::path file =
            folder / std::format("throbber-{:04}.png", frames.size() + 1);
        if (!std::filesystem::exists(file, absent)) {
            break;
        }
        std::optional<gpu2d::Texture> frame = picture(device, file);
        if (!frame) {
            return nullptr;
        }
        frames.push_back(std::move(*frame));
    }
    if (!ground || frames.empty()) {
        return nullptr;
    }
    lucent::info("shell", "opening from the boot splash");
    return std::make_unique<OpeningSplash>(std::move(*ground), std::move(frames));
}

void OpeningSplash::draw(gpu2d::Canvas& canvas, const gpu2d::Surface& target,
                         OpeningFade::Clock::time_point now, bool ready) {
    const auto opacity = static_cast<std::uint8_t>(std::lround(255.0F * fade_.next(now, ready)));
    const gpu2d::Colour tint{255, 255, 255, opacity};
    const auto played = static_cast<std::size_t>(fade_.up() * frames_.size() / playedIn);
    const gpu2d::Texture& frame = frames_[played % frames_.size()];
    const auto width = static_cast<float>(target.width);
    const auto height = static_cast<float>(target.height);
    const auto across = static_cast<float>(frame.width());
    const auto down = static_cast<float>(frame.height());
    const gpu2d::Rect at{std::floor((width - across) / 2.0F), std::floor((height - down) / 2.0F),
                         across, down};
    // A frame holds its own ground, so the ground goes around it: twice over would fade unevenly.
    const std::array around{gpu2d::Rect{0.0F, 0.0F, width, at.y},
                            gpu2d::Rect{0.0F, at.y, at.x, down},
                            gpu2d::Rect{at.x + across, at.y, width - at.x - across, down},
                            gpu2d::Rect{0.0F, at.y + down, width, height - at.y - down}};
    for (const gpu2d::Rect& part : around) {
        canvas.image(ground_.view(), {0.0F, 0.0F, 1.0F, 1.0F}, part, tint);
    }
    canvas.image(frame.view(), {0.0F, 0.0F, across, down}, at, tint);
}

} // namespace opensu::app
