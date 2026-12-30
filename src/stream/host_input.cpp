#include "host_input.hpp"

#include <optional>

#include "gamepad/remote_pad.hpp"
#include "lucent/log.h"
#include "screen_input.hpp"

namespace opensu::stream {

class HostInput::Devices {
  public:
    Devices(const std::optional<display::GameDisplaySource>& screen,
            const std::shared_ptr<gamepad::VirtualPad>& seat, bool lent, GuestPads pads) {
        if (pads == GuestPads::Made) {
            pad.emplace(seat, lent);
        }
        if (screen) {
            this->screen.emplace(*screen);
        }
    }

    std::optional<gamepad::RemotePad> pad;
    /// The guest's mapping as last applied.
    std::optional<wire::PadMapping> mapping;
    std::optional<ScreenInput> screen;

    /// Lets go of every key, button and pad control held.
    void release() {
        if (screen) {
            screen->release();
        }
        if (pad) {
            pad->rest();
        }
    }
};

HostInput::HostInput(const std::optional<display::GameDisplaySource>& screen,
                     const std::shared_ptr<gamepad::VirtualPad>& seat, bool lent, GuestPads pads)
    : devices_{std::make_unique<Devices>(screen, seat, lent, pads)} {
    if (screen) {
        lucent::info("remote", "the guest's keys and pointer go to the stage");
    }
}

HostInput::~HostInput() {
    devices_->release();
}

void HostInput::rest() {
    devices_->release();
}

void HostInput::pad(const wire::PadState& state) {
    if (!devices_->pad) {
        return;
    }
    devices_->pad->follow(gamepad::PadSnapshot{.buttons = state.buttons,
                                               .sticks = gamepad::Sticks{.leftX = state.leftX,
                                                                         .leftY = state.leftY,
                                                                         .rightX = state.rightX,
                                                                         .rightY = state.rightY},
                                               .leftTrigger = state.leftTrigger,
                                               .rightTrigger = state.rightTrigger});
}

void HostInput::motion(const wire::PadMotion& motion) {
    if (!devices_->pad) {
        return;
    }
    devices_->pad->move(gamepad::Motion{
        .gyro = motion.gyro, .accel = motion.accel, .timestampUs = motion.timestampUs});
}

std::vector<gamepad::Rumble> HostInput::takeRumble() {
    return devices_->pad ? devices_->pad->takeRumble() : std::vector<gamepad::Rumble>{};
}

void HostInput::mapping(const wire::PadMapping& mapping) {
    if (!devices_->pad || devices_->mapping == mapping) {
        return;
    }
    devices_->mapping = mapping;
    devices_->pad->setMapping(mapping.map, mapping.holdDelay);
    lucent::info("remote", "the guest's pad plays with its mapping of {} buttons and {} chords",
                 mapping.map.buttons.size(), mapping.map.chords.size());
}

std::shared_ptr<gamepad::VirtualPad> HostInput::seat() {
    if (!devices_->pad) {
        return nullptr;
    }
    devices_->pad->rest();
    return devices_->pad->pad();
}

std::string HostInput::padNode() const {
    return devices_->pad ? devices_->pad->node().string() : std::string{"none"};
}

void HostInput::keys(const wire::KeyState& state) {
    if (devices_->screen) {
        devices_->screen->keys(state);
    }
}

void HostInput::mouse(const wire::MouseState& state) {
    if (devices_->screen) {
        devices_->screen->mouse(state);
    }
}

} // namespace opensu::stream
