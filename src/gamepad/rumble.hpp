// rumble — what a pad's motors are asked to do, on every OS: by a game on a virtual pad here
// (`pad_rumble`), or by a game on another openSU over remote play.
#pragma once

#include <cstdint>

namespace opensu::gamepad {

/// What the motors are asked to do: both at 0 stops them.
struct Rumble {
    std::uint16_t strong{};
    std::uint16_t weak{};
    /// Milliseconds; 0 plays until the next.
    std::uint16_t length{};
    /// How many times it plays.
    std::int32_t count{1};

    [[nodiscard]] bool stops() const noexcept {
        return strong == 0 && weak == 0;
    }
    bool operator==(const Rumble&) const = default;
};

} // namespace opensu::gamepad
