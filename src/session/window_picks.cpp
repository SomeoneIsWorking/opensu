#include "window_picks.hpp"

#include <algorithm>

namespace opensu::session {
namespace {

bool shows(const std::vector<FocusableWindow>& shown, std::uint64_t window) {
    return std::ranges::find(shown, window, &FocusableWindow::window) != shown.end();
}

bool holds(const std::vector<std::uint64_t>& windows, std::uint64_t window) {
    return std::ranges::find(windows, window) != windows.end();
}

} // namespace

void WindowPicks::pick(std::string_view game, std::uint64_t window,
                       const std::vector<FocusableWindow>& shown) {
    std::erase_if(picks_, [game](const Pick& pick) {
        return pick.game == game;
    });
    Pick pick{.game = std::string{game}, .window = window, .known = {}, .opened = {}};
    pick.known.reserve(shown.size());
    for (const FocusableWindow& one : shown) {
        pick.known.push_back(one.window);
    }
    picks_.push_back(std::move(pick));
}

std::optional<std::uint64_t> WindowPicks::held(std::string_view game,
                                               const std::vector<FocusableWindow>& shown,
                                               const Owners& owners) {
    const auto closed = [&shown](std::uint64_t window) {
        return !shows(shown, window);
    };
    std::erase_if(picks_, [&closed](const Pick& pick) {
        return closed(pick.window);
    });
    for (Pick& pick : picks_) {
        // A window that closed and shows again was opened again.
        std::erase_if(pick.known, closed);
        std::erase_if(pick.opened, closed);
    }
    const auto found = std::ranges::find(picks_, game, &Pick::game);
    if (found == picks_.end()) {
        return std::nullopt;
    }
    std::vector<FocusableWindow> fresh;
    for (const FocusableWindow& one : shown) {
        if (!holds(found->known, one.window) && !holds(found->opened, one.window)) {
            fresh.push_back(one);
        }
    }
    if (!fresh.empty()) {
        const std::vector<FocusableWindow> own = ownedBy(fresh, owners());
        for (const FocusableWindow& one : fresh) {
            (shows(own, one.window) ? found->opened : found->known).push_back(one.window);
        }
    }
    return found->opened.empty() ? std::optional{found->window} : std::nullopt;
}

} // namespace opensu::session
