#include "mouse_mode.hpp"

#include <utility>

namespace opensu::app {

void MouseMode::choose(const std::string& id, bool on) {
    chosen_[id] = on;
}

void MouseMode::forget(const std::string& id) {
    chosen_.erase(id);
}

bool MouseMode::on(const std::string& id, const input::ButtonMap& map) const {
    return !applied(id, map).stickMice().empty();
}

input::ButtonMap MouseMode::applied(const std::string& id, input::ButtonMap map) const {
    const auto chosen = chosen_.find(id);
    if (chosen == chosen_.end()) {
        return map;
    }
    if (!chosen->second) {
        map.dropMouse();
    } else if (map.stickMice().empty()) {
        map.overlay(input::mouseGamePreset());
    }
    return map;
}

} // namespace opensu::app
