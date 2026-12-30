#include "controller_roster.hpp"

#include <algorithm>
#include <utility>

namespace opensu::app {

void ControllerRoster::note(const gamepad::Event& event) {
    if (event.kind != gamepad::Event::Kind::Button || event.source.empty()) {
        return;
    }
    if (event.pressed) {
        lastPressed_ = event.source;
    }
    Held next = held_.get();
    std::vector<gamepad::Button>& held = next[event.source];
    if (!event.pressed) {
        std::erase(held, event.button);
    } else if (std::ranges::find(held, event.button) == held.end()) {
        held.push_back(event.button);
    }
    if (held.empty()) {
        next.erase(event.source);
    }
    held_.set(std::move(next));
}

std::vector<ControllerStatus> ControllerRoster::controllers(Clock::time_point now) {
    std::vector<ControllerStatus> list;
    std::set<std::string> present;
    for (const gamepad::PadInfo& pad : sources_.pads()) {
        ControllerStatus status;
        status.id = pad.id;
        status.name = pad.name;
        status.uniq = pad.uniq;
        status.calibration = pad.calibration;
        status.joyCons = pad.joyCons;
        status.builtIn = pad.ownControls;
        status.player = list.size() + 1;
        if (const auto held = held_.get().find(pad.id); held != held_.get().end()) {
            status.held = held->second;
        }
        Reading& reading = batteries_[pad.id];
        if (reading.at == Clock::time_point{} || now - reading.at >= batteryLife) {
            reading.battery = sources_.battery(pad);
            reading.at = now;
        }
        status.battery = reading.battery;
        present.insert(pad.id);
        list.push_back(std::move(status));
    }
    // A pad that left holds nothing and has no battery to remember.
    Held held = held_.get();
    std::erase_if(held, [&present](const auto& entry) {
        return !present.contains(entry.first);
    });
    held_.set(std::move(held));
    std::erase_if(batteries_, [&present](const auto& entry) {
        return !present.contains(entry.first);
    });
    return list;
}

} // namespace opensu::app
