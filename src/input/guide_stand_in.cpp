#include "guide_stand_in.hpp"

namespace paintedwall::input {

namespace {

gamepad::Event guideEdge(const std::string& source, bool pressed) {
    return gamepad::Event{.kind = gamepad::Event::Kind::Button,
                          .button = gamepad::Button::Guide,
                          .pressed = pressed,
                          .device = {},
                          .source = source};
}

} // namespace

std::vector<gamepad::Event> GuideStandIn::feed(std::vector<gamepad::Event> events,
                                               Clock::time_point at) {
    std::vector<gamepad::Event> added;
    for (const gamepad::Event& event : events) {
        if (event.kind == gamepad::Event::Kind::Disconnected) {
            if (const auto found = pads_.find(event.source); found != pads_.end()) {
                if (found->second.guideDown) {
                    added.push_back(guideEdge(event.source, false));
                }
                pads_.erase(found);
            }
            continue;
        }
        if (event.kind != gamepad::Event::Kind::Button ||
            (event.button != gamepad::Button::Start && event.button != gamepad::Button::Select)) {
            continue;
        }
        Held& held = pads_[event.source];
        (event.button == gamepad::Button::Start ? held.start : held.select) = event.pressed;
        if (held.start && held.select) {
            if (!held.since) {
                held.since = at;
            }
            continue;
        }
        held.since.reset();
        if (held.guideDown) {
            held.guideDown = false;
            added.push_back(guideEdge(event.source, false));
        }
    }
    for (auto& [source, held] : pads_) {
        if (held.since && !held.guideDown && at - *held.since >= guideStandInHold) {
            held.guideDown = true;
            added.push_back(guideEdge(source, true));
        }
    }
    events.insert(events.end(), added.begin(), added.end());
    return events;
}

} // namespace paintedwall::input
