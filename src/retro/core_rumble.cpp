#include "core_rumble.hpp"

#include <utility>

namespace opensu::retro {

bool CoreRumble::ask(unsigned port, retro_rumble_effect motor, std::uint16_t strength) noexcept {
    if (port >= asked_.size()) {
        return false;
    }
    switch (motor) {
    case RETRO_RUMBLE_STRONG:
        asked_[port].strong = strength;
        return true;
    case RETRO_RUMBLE_WEAK:
        asked_[port].weak = strength;
        return true;
    default:
        return false;
    }
}

void CoreRumble::service(const Joypad& joypad, bool resting, const Play& play) {
    for (unsigned port = 0; port + first_ < asked_.size(); ++port) {
        Playing next{joypad.lastOn(port), resting ? gamepad::Rumble{} : asked_[port + first_]};
        Playing& now = playing_[port];
        if (next.source == now.source && next.rumble == now.rumble) {
            continue;
        }
        if (!now.source.empty() && next.source != now.source && !now.rumble.stops()) {
            play(now.source, {});
        }
        if (!next.source.empty() && (next.source == now.source || !next.rumble.stops())) {
            play(next.source, next.rumble);
        }
        now = std::move(next);
    }
}

} // namespace opensu::retro
