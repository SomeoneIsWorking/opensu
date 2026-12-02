#include "guide_stand_in.hpp"

namespace paintedwall::gamepad {

namespace {

Event guideEdge(const std::string& source, bool pressed) {
    return Event{.kind = Event::Kind::Button,
                 .button = Button::Guide,
                 .pressed = pressed,
                 .device = {},
                 .source = source};
}

} // namespace

std::vector<Event> GuideStandIn::feed(const std::vector<Event>& events, Clock::time_point at) {
    std::vector<Event> out;
    out.reserve(events.size());
    for (const Event& event : events) {
        if (event.kind == Event::Kind::Disconnected) {
            if (const auto found = pads_.find(event.source); found != pads_.end()) {
                if (found->second.guideDown) {
                    out.push_back(guideEdge(event.source, false));
                }
                pads_.erase(found);
            }
            out.push_back(event);
            continue;
        }
        if (event.kind != Event::Kind::Button) {
            out.push_back(event);
            continue;
        }
        Held& held = pads_[event.source];
        const bool reached = held.since && at - *held.since >= guideStandInHold;
        if (event.button != Button::Start && event.button != Button::Select) {
            if (event.pressed && reached && !held.guideDown) {
                held.guideDown = true;
                out.push_back(guideEdge(event.source, true));
            }
            out.push_back(event);
            continue;
        }
        out.push_back(event);
        (event.button == Button::Start ? held.start : held.select) = event.pressed;
        if (held.start && held.select) {
            if (!held.since) {
                held.since = at;
            }
            continue;
        }
        if (held.guideDown) {
            out.push_back(guideEdge(event.source, false));
        } else if (reached) {
            out.push_back(guideEdge(event.source, true));
            out.push_back(guideEdge(event.source, false));
        }
        held.since.reset();
        held.guideDown = false;
    }
    return out;
}

} // namespace paintedwall::gamepad
