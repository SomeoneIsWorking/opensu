// host_input — what one guest's player does, done on the host: their pad as a virtual pad of
// openSU's own through their mapping for the game (`gamepad::RemotePad`), and for the guest
// the game was started for their keys and their pointer through the input emulation of the
// Gamescope the game runs in, the pointer over the picture they see, so
// they reach the game alone and never the desktop. Each state arrives whole; only what changed is
// done. Called from the stream's thread only.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gamepad/rumble.hpp"
#include "screen_input.hpp"
#include "stream_wire.hpp"

namespace opensu::gamepad {
class VirtualPad;
}

namespace opensu::stream {

class HostInput {
  public:
    /// The Gamescope a guest's keys and pointer go to.
    using Screen = ScreenInput::Screen;

    /// Opens a virtual pad, or plays `seat`: one lent by the pads here when `lent`, else one made
    /// for this guest (a DualShock 4 for a pad with motion sensors); and `screen` when there is
    /// one for the keys and pointer (without, they are dropped). Throws `std::runtime_error` (or
    /// `std::system_error` for uinput) saying why it cannot.
    HostInput(const std::optional<Screen>& screen, const std::shared_ptr<gamepad::VirtualPad>& seat,
              bool lent);
    ~HostInput();
    HostInput(const HostInput&) = delete;
    HostInput& operator=(const HostInput&) = delete;
    HostInput(HostInput&&) = delete;
    HostInput& operator=(HostInput&&) = delete;

    void pad(const wire::PadState& state);
    /// The motion of the guest's pad, which a DualShock 4 seat plays; dropped on any other.
    void motion(const wire::PadMotion& motion);
    void keys(const wire::KeyState& state);
    void mouse(const wire::MouseState& state);
    void mapping(const wire::PadMapping& mapping);
    /// Lets go of everything held, as the stream that played it ended.
    void rest();
    /// What the game asked of the guest's pad's motors since the last call, oldest first.
    [[nodiscard]] std::vector<gamepad::Rumble> takeRumble();
    /// The evdev node of the guest's pad here.
    [[nodiscard]] std::string padNode() const;
    /// The virtual pad the guest's seat plays, at rest, for the player here to take over; null
    /// where there is none.
    [[nodiscard]] std::shared_ptr<gamepad::VirtualPad> seat();

  private:
    /// The virtual pad, the X display and the pointer, and what each was last given.
    class Devices;
    std::unique_ptr<Devices> devices_;
};

} // namespace opensu::stream
