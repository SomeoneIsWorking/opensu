// pad_listing — where games list a pad among the others: as SDL sorts them, by joystick number,
// then by event number.
#pragma once

#include <compare>
#include <filesystem>

namespace opensu::gamepad {

struct PadListing {
    /// The pads with a joystick number come first.
    bool noJoystick{true};
    int number{0};

    auto operator<=>(const PadListing&) const = default;
};

/// The listing of the pad at `node` (`/dev/input/event15`), its joystick number read from
/// `classes`.
[[nodiscard]] PadListing listingOf(const std::filesystem::path& node,
                                   const std::filesystem::path& classes = "/sys/class/input");

} // namespace opensu::gamepad
