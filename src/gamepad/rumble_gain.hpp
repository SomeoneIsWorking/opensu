// rumble_gain — how strongly a pad rumbles: the force-feedback gain (`FF_GAIN`) that every
// ff-memless pad driver (xpad, xone, hid-playstation and others) scales its effects by, written to
// the pad's event node. A pad without it, or a node this user cannot write, keeps its own strength.
#pragma once

#include <filesystem>
#include <string>

namespace opensu::gamepad {

/// FF_GAIN's value for `percent` of full strength, kept within 0 to 100.
[[nodiscard]] int rumbleGain(int percent) noexcept;
/// The percent of full strength FF_GAIN's `value` stands for.
[[nodiscard]] int rumblePercent(int value) noexcept;

/// Writes the gain for `percent` to the event node `node`; empty when done, else why not.
[[nodiscard]] std::string writeRumbleGain(const std::filesystem::path& node, int percent);

} // namespace opensu::gamepad
