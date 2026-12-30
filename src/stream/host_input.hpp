// host_input — what one guest's player does, done on the host: their pad as a virtual pad of
// openSU's own through their mapping for the game (`gamepad::RemotePad`), and for the guest
// the game was started for their keys and their pointer through the input emulation of the
// Gamescope the game runs in, the pointer over the picture they see, so
// they reach the game alone and never the desktop. Each state arrives whole; only what changed is
// done. Called from the stream's thread only.
#pragma once

#include <cstdint>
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

/// Whether guests get a pad here. A hidden run makes none: a virtual pad is the whole machine's,
/// and the player's desktop would read it.
enum class GuestPads : std::uint8_t {
    Made,
    None,
};

class HostInput {
  public:
    /// Opens a virtual pad, or plays `seat`: one lent by the pads here when `lent`, else one made
    /// for this guest (one that carries motion for a pad with sensors); and the Gamescope `screen`
    /// for the keys and pointer (without one, they are dropped). Throws `std::runtime_error` (or
    /// `std::system_error` for uinput) saying why it cannot.
    /// With `GuestPads::None` there is no pad, and what the guest's does is dropped.
    HostInput(const std::optional<display::GameDisplaySource>& screen,
              const std::shared_ptr<gamepad::VirtualPad>& seat, bool lent, GuestPads pads);
    ~HostInput();
    HostInput(const HostInput&) = delete;
    HostInput& operator=(const HostInput&) = delete;
    HostInput(HostInput&&) = delete;
    HostInput& operator=(HostInput&&) = delete;

    void pad(const wire::PadState& state);
    /// The motion of the guest's pad, which a seat that carries motion plays; dropped on any other.
    void motion(const wire::PadMotion& motion);
    void keys(const wire::KeyState& state);
    void mouse(const wire::MouseState& state);
    void mapping(const wire::PadMapping& mapping);
    /// Lets go of everything held, as the stream that played it ended.
    void rest();
    /// What the game asked of the guest's pad's motors since the last call, oldest first.
    [[nodiscard]] std::vector<gamepad::Rumble> takeRumble();
    /// The evdev node of the guest's pad here; "none" without one.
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
