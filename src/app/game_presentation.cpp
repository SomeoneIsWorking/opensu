#include "game_presentation.hpp"

#include <algorithm>
#include <format>

#include "display/recommended_scale.hpp"
#include "library/emulator_choice.hpp"
#include "library/lossless_scaling.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

/// Gamescope's sharpness when it starts (`--sharpness`'s default).
constexpr std::uint32_t gamescopeDefaultSharpness = 2;
/// The longest side of a guest's screen a game is drawn at: an 8K television's.
constexpr double longestGuestSide = 7680.0;

} // namespace

bool GamePresentation::FollowedGame::take(const library::Game* game) {
    const bool same = game == nullptr ? !game_ : game_ && game_->id == game->id;
    if (same) {
        return false;
    }
    if (game == nullptr) {
        game_.reset();
    } else {
        game_ = *game;
    }
    return true;
}

GamePresentation::GamePresentation(const GameSettings& gameSettings,
                                   std::unique_ptr<PresentationOutput> output,
                                   std::function<std::optional<std::filesystem::path>()> findDll)
    : gameSettings_{gameSettings}, output_{std::move(output)}, findDll_{std::move(findDll)},
      upscale_{Upscale{.sharpness = gamescopeDefaultSharpness}} {
    if (supported()) {
        findLossless();
    }
}

void GamePresentation::setScreen(const display::Output& screen) {
    const settings::ScreenSize size{.width = screen.width, .height = screen.height};
    if (screen_ == size && refreshHz_ == screen.refreshHz) {
        return;
    }
    screen_ = size;
    refreshHz_ = screen.refreshHz;
    lucent::info("scaling", "the screen is {} x {} at {} Hz", screen.width, screen.height,
                 screen.refreshHz);
    if (!output_) {
        return;
    }
    applyOutput();
    if (running_.get() == nullptr) {
        applyScaling(true);
    }
}

void GamePresentation::applyOutput() {
    if (!screen_) {
        return;
    }
    display::Output screen{
        .width = screen_->width, .height = screen_->height, .refreshHz = refreshHz_};
    if (remote_ && running_.get() != nullptr) {
        // The stream shows the output, so a larger screen there would only be shrunk.
        const settings::ScreenSize shown = shownOn().value();
        screen = stage_.value_or(screen);
        screen.width = std::max(screen.width, shown.width);
        screen.height = std::max(screen.height, shown.height);
    }
    if (stage_ == screen) {
        return;
    }
    output_->setOutput(screen);
    stage_ = screen;
}

void GamePresentation::showOn(std::optional<settings::ScreenSize> remote) {
    if (remote_ == remote) {
        return;
    }
    remote_ = remote;
    if (remote) {
        lucent::info("scaling", "the player is on a {} x {} screen elsewhere", remote->width,
                     remote->height);
    } else {
        lucent::info("scaling", "the player is on this screen");
    }
    if (output_ && screen_ && running_.get() != nullptr) {
        applyOutput();
        applyScaling(true);
    }
}

std::optional<settings::ScreenSize> GamePresentation::shownOn() const {
    if (!screen_ || !remote_ || remote_->width <= 0 || remote_->height <= 0) {
        return screen_;
    }
    const double fit =
        std::min(1.0, longestGuestSide / std::max(remote_->width, remote_->height));
    return settings::ScreenSize{.width = static_cast<int>(remote_->width * fit),
                                .height = static_cast<int>(remote_->height * fit)};
}

void GamePresentation::follow(const library::Game* inFront, const library::Game* running) {
    if (!output_) {
        return;
    }
    output_->service();
    if (front_.take(inFront)) {
        if (inFront != nullptr) {
            findLossless();
        }
        applyFrameGen();
    } else if (!frameGen_.written()) {
        applyFrameGen();
    }
    if (screen_ && running_.take(running)) {
        applyOutput();
        applyScaling(true);
    }
}

void GamePresentation::changed() {
    if (!output_) {
        return;
    }
    applyFrameGen();
    if (screen_ && running_.get() != nullptr) {
        // A game reads its screen's size as it starts; a new one waits for its next launch.
        applyScaling(false);
    }
}

void GamePresentation::findLossless() {
    dll_ = findDll_();
    lacksShaders_ = dll_ && library::lacksReadableShaders(*dll_);
    if (lacksShaders_) {
        dll_.reset();
    }
}

std::string GamePresentation::losslessNote() const {
    if (dll_) {
        return "Lossless Scaling's shaders, from your Steam install";
    }
    return lacksShaders_ ? "This version of Lossless Scaling has no shaders that work here"
                         : "Needs Lossless Scaling, installed through Steam";
}

std::optional<FrameGenRequest> GamePresentation::wantedFrameGen() const {
    const library::Game* front = front_.get();
    if (front == nullptr || !dll_) {
        return std::nullopt;
    }
    const settings::FrameGenSettings resolved =
        settings::resolveFrameGen(gameSettings_.layers(), library::layerKeysOf(*front));
    // Gamescope's generator is Lossless Scaling's; openSU's runs in the built-in runner.
    if (resolved.mode == settings::FrameGenMode::Off ||
        resolved.generator == settings::FrameGenGenerator::OpenSU) {
        return std::nullopt;
    }
    return FrameGenRequest{resolved, *dll_};
}

bool GamePresentation::wantsOwnGenerator(const library::Game& game) const {
    if (!supported()) {
        return false;
    }
    const settings::FrameGenSettings resolved =
        settings::resolveFrameGen(gameSettings_.layers(), library::layerKeysOf(game));
    return resolved.mode != settings::FrameGenMode::Off &&
           resolved.generator == settings::FrameGenGenerator::OpenSU;
}

void GamePresentation::applyFrameGen() {
    std::optional<FrameGenRequest> request = wantedFrameGen();
    if (!frameGen_.differs(request)) {
        return;
    }
    const library::Game* front = front_.get();
    const std::string title = front != nullptr ? front->title : std::string{};
    if (!request) {
        output_->stopGenerating();
        lucent::info("framegen", "frame generation off{}",
                     front != nullptr
                         ? " for " + title +
                               (dll_            ? ""
                                : lacksShaders_ ? ": Lossless.dll has no SPIR-V shaders"
                                                : ": no Lossless.dll")
                         : std::string{": no game in front"});
    } else {
        output_->generate(*request);
        const settings::FrameGenSettings& on = request->settings;
        lucent::info("framegen",
                     "frame generation for {}: {}, ratio {}, target {} (0 is the display's), max "
                     "{}, tolerance {}, {}, flow scale {}%, {}",
                     title, on.mode == settings::FrameGenMode::Adaptive ? "adaptive" : "fixed",
                     on.ratioThousandths, on.targetThousandths, on.maxGenerated,
                     on.toleranceThousandths, on.performance ? "performance" : "balanced",
                     on.flowScalePercent, request->dll.string());
    }
    frameGen_.wrote(std::move(request));
}

void GamePresentation::applyScaling(bool resize) {
    const library::Game* game = running_.get();
    settings::ScreenSize size = screen_.value();
    Upscale upscale{.sharpness = gamescopeDefaultSharpness};
    bool keepsSizes = false;
    if (game != nullptr) {
        const settings::ScalingSettings resolved = settings::resolveScaling(
            gameSettings_.layers(), library::layerKeysOf(*game), settings::Upscaler::Gamescope);
        size = resolved.renderSize(shownOn().value());
        upscale = Upscale{.filter = resolved.filter, .sharpness = resolved.gamescopeSharpness()};
        keepsSizes = !resolved.fillsScreen;
    }
    const std::string title = game != nullptr ? game->title : std::string{"no game"};
    const display::Output seen{.width = size.width,
                               .height = size.height,
                               .refreshHz = stage_ ? stage_->refreshHz : refreshHz_};
    if (resize && size_.differs(seen)) {
        output_->resize(size);
        size_.wrote(seen);
        lucent::info("scaling", "{}: games see a {} x {} screen", title, size.width, size.height);
    }
    if (resize && keepsWindowSizes_.differs(keepsSizes)) {
        output_->keepWindowSizes(keepsSizes);
        keepsWindowSizes_.wrote(keepsSizes);
    }
    if (upscale_.differs(upscale)) {
        output_->upscale(upscale);
        upscale_.wrote(upscale);
        lucent::info("scaling", "{}: upscaled with {}, Gamescope sharpness {}", title,
                     settings::scalingFilterChoices[static_cast<std::size_t>(upscale.filter)].key,
                     upscale.sharpness);
    }
}

std::vector<std::string> GamePresentation::launchEnvironment(float pixelsPerDp) const {
    const std::optional<display::Output>& told = size_.value();
    if (!active() || !screen_ || !told || keepsWindowSizes_.value() == true) {
        return {};
    }
    const display::Output& seen = *told;
    const auto shortSide = [](int width, int height) {
        return static_cast<float>(std::min(width, height));
    };
    // How far away a guest's screen is seen from is not known here.
    const float onScreen =
        remote_ ? display::recommendedScale({.width = seen.width, .height = seen.height}, {})
                : pixelsPerDp * shortSide(seen.width, seen.height) /
                      shortSide(screen_->width, screen_->height);
    if (onScreen <= 1.0F) {
        return {};
    }
    return {std::format("SDL_VIDEO_X11_SCALING_FACTOR={:.2f}", onScreen)};
}

std::string GamePresentation::noted(std::string text) const {
    if (!active()) {
        text += " · applies in " OPENSU_DISPLAY_NAME "'s Gamescope session";
    }
    return text;
}

PresentationSummary GamePresentation::frameGenSummary(const settings::SettingLookup& applies,
                                                      const std::string& where) const {
    const settings::FrameGenSettings resolved = settings::resolveFrameGen(applies, where);
    if (resolved.generator == settings::FrameGenGenerator::OpenSU) {
        return PresentationSummary{.id = "framegen.summary",
                                   .line = settings::frameGenSummary(resolved),
                                   .note = OPENSU_DISPLAY_NAME
                                   "'s own, for games the libretro runner plays"};
    }
    return PresentationSummary{.id = "framegen.summary",
                               .line = settings::frameGenSummary(resolved),
                               .note = losslessNote() +
                                       (active() ? ""
                                                 : " · outside " OPENSU_DISPLAY_NAME
                                                   "'s Gamescope session, for games the libretro "
                                                   "runner plays")};
}

PresentationSummary GamePresentation::scalingSummary(const settings::SettingLookup& applies,
                                                     const std::string& where) const {
    return PresentationSummary{
        .id = "scaling.summary",
        .line = settings::scalingSummary(
            settings::resolveScaling(applies, where, settings::Upscaler::Gamescope), screen_,
            settings::Upscaler::Gamescope),
        .note = noted("Gamescope draws the game at this size and upscales it to the screen")};
}

} // namespace opensu::app
