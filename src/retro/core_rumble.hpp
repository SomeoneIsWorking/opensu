// core_rumble — what a core asks of each port's two motors, played on the pad that port was last
// played with.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>

#include <libretro.h>

#include "gamepad/rumble.hpp"
#include "joypad.hpp"

namespace opensu::retro {

class CoreRumble {
  public:
    /// Plays a rumble on the pad `source`.
    using Play = std::function<void(const std::string& source, const gamepad::Rumble& rumble)>;

    /// The player here plays the core's port `port`, as in a netplay session, and no other.
    void playedHere(unsigned port) noexcept {
        first_ = port;
    }

    /// One motor's strength on `port` from now on; false for a port or motor there is not.
    bool ask(unsigned port, retro_rumble_effect motor, std::uint16_t strength) noexcept;

    /// Tells `play` what changed since the last call, on the pads `joypad` was played with; a
    /// `resting` game's motors stand still.
    void service(const Joypad& joypad, bool resting, const Play& play);

  private:
    struct Playing {
        std::string source;
        gamepad::Rumble rumble;
    };

    unsigned first_{0};
    std::array<gamepad::Rumble, maxPlayers> asked_{};
    /// By the joypad's port.
    std::array<Playing, maxPlayers> playing_{};
};

} // namespace opensu::retro
