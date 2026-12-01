#include "focus.hpp"

#include <algorithm>

namespace paintedwall::display {

FocusHolder holderOf(const FocusedWindow& focused, const FocusParties& parties) {
    if (focused.window == 0 || focused.window == parties.ownWindow) {
        return FocusHolder::PaintedWall;
    }
    if (focused.appId == steamAppId) {
        return FocusHolder::BigPicture;
    }
    const bool gameRuns = !parties.game.empty();
    if (!focused.pid) {
        return gameRuns ? FocusHolder::Game : FocusHolder::PaintedWall;
    }
    if (*focused.pid == parties.self) {
        return FocusHolder::PaintedWall;
    }
    if (std::ranges::find(parties.game, *focused.pid) != parties.game.end()) {
        return FocusHolder::Game;
    }
    return FocusHolder::Other;
}

} // namespace paintedwall::display
