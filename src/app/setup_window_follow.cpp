#include "setup_window_follow.hpp"

#include <utility>

#include "lucent/log.h"

namespace opensu::app {
namespace {

constexpr std::chrono::seconds readEvery{1};

} // namespace

SetupWindowFollow::SetupWindowFollow(library::SetupWindows known, Hooks hooks)
    : known_{std::move(known)}, hooks_{std::move(hooks)} {
}

const std::string& SetupWindowFollow::follow(const library::Game* game,
                                             const std::optional<display::FocusedWindow>& focused,
                                             Clock::time_point now) {
    if (game == nullptr || !focused || focused->window == 0) {
        game_.clear();
        window_ = 0;
        shows_.clear();
        return shows_;
    }
    if (game->id == game_ && focused->window == window_ && now < readAgain_) {
        return shows_;
    }
    game_ = game->id;
    window_ = focused->window;
    readAgain_ = now + readEvery;
    const std::string title = hooks_.title(window_);
    const std::string program = focused->pid ? hooks_.program(*focused->pid) : std::string{};
    const bool setup = known_.has(*game, title, program);
    if (setup && shows_ != game->id) {
        lucent::info("pads", "{} shows its setup window \"{}\"", game->title, title);
    }
    shows_ = setup ? game->id : std::string{};
    return shows_;
}

} // namespace opensu::app
