#include "mouse_mode.hpp"

#include <utility>

namespace opensu::app {

void MouseMode::choose(const std::string& id, bool on) {
    chosen_[id] = on;
}

void MouseMode::forget(const std::string& id) {
    chosen_.erase(id);
}

bool MouseMode::showSetup(const std::string& id) {
    return std::exchange(setup_, id) != id;
}

bool MouseMode::on(const std::string& id, const input::ButtonMap& map) const {
    return !applied(id, map).stickMice().empty();
}

input::ButtonMap MouseMode::applied(const std::string& id, input::ButtonMap map) const {
    const auto chosen = chosen_.find(id);
    if (chosen == chosen_.end() && (setup_.empty() || setup_ != id)) {
        return map;
    }
    if (chosen != chosen_.end() && !chosen->second) {
        map.dropMouse();
    } else if (map.stickMice().empty()) {
        map.overlay(input::mouseGamePreset());
    }
    return map;
}

} // namespace opensu::app
