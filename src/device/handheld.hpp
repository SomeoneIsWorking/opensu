// handheld — which handheld this machine is, from its firmware's product name, for what only that
// handheld needs; its built-in controller, and the keyboard device beside it that carries some of
// that controller's buttons.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace opensu::device {

/// Where the firmware's identity is read on Linux.
inline constexpr std::string_view dmiDir{"/sys/class/dmi/id"};

/// Whether `dmi` names an ASUS ROG Ally (the Ally and the Ally X); false where it cannot be read.
[[nodiscard]] bool rogAlly(const std::filesystem::path& dmi = std::filesystem::path{dmiDir});

/// The machine's product family as its firmware names it ("ROG Ally"); empty where it cannot be
/// read.
[[nodiscard]] std::string family(const std::filesystem::path& dmi = std::filesystem::path{dmiDir});

/// Whether the input device named `name` with these ids is a handheld's companion keys: a keyboard
/// device of its driver's that carries buttons of the built-in pad. The ROG Ally's is
/// hid_asus_ally's "ASUS ROG Ally Config" on the MCU's N-KEY device (0b05:1abe), with the two
/// buttons beside the screen.
[[nodiscard]] bool companionKeys(std::string_view name, std::uint16_t vendor,
                                 std::uint16_t product);

/// Whether the device behind input node `node` sits on a port the firmware calls fixed
/// (`removable`), as a handheld's built-in controller does; false for a removable or virtual one.
[[nodiscard]] bool fixedPort(const std::filesystem::path& node);

} // namespace opensu::device
