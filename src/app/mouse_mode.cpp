#include "mouse_mode.hpp"

#include <utility>

namespace opensu::app {

void MouseMode::choose(const std::string& id, bool on) {
    State next = state_.get();
    next.chosen[id] = on;
    state_.set(std::move(next));
}

void MouseMode::forget(const std::string& id) {
    State next = state_.get();
    next.chosen.erase(id);
    state_.set(std::move(next));
}

bool MouseMode::showSetup(const std::string& id) {
    State next = state_.get();
    const bool changed = std::exchange(next.setup, id) != id;
    state_.set(std::move(next));
    return changed;
}

bool MouseMode::on(const std::string& id, const input::ButtonMap& map) const {
    return !applied(id, map).stickMice().empty();
}

input::ButtonMap MouseMode::applied(const std::string& id, input::ButtonMap map) const {
    const State& state = state_.get();
    const auto chosen = state.chosen.find(id);
    if (chosen == state.chosen.end() && (state.setup.empty() || state.setup != id)) {
        return map;
    }
    if (chosen != state.chosen.end() && !chosen->second) {
        map.dropMouse();
    } else if (map.stickMice().empty()) {
        map.overlay(input::mouseGamePreset());
    }
    return map;
}

} // namespace opensu::app
