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

/// Whether the input device named `name` with these ids may be a handheld's companion keys: a
/// keyboard device of its drivers' that carries buttons of the built-in pad. The ROG Ally's MCU
/// (N-KEY, 0b05:1abe) has two: hid_asus_ally's "ASUS ROG Ally Config", with the two buttons beside
/// the screen, and hid-asus's "ASUSTeK Computer Inc. N-KEY Device" keyboard, with the back buttons
/// once `mapBackButtons` has run.
[[nodiscard]] bool companionKeys(std::string_view name, std::uint16_t vendor,
                                 std::uint16_t product);

/// Has the ROG Ally's MCU send its back buttons, M1 and M2, as `KEY_F14` and `KEY_F15` on its N-KEY
/// keyboard, through hid_asus_ally's attributes beside the Config device at input node `node`; by
/// default they send keys no driver maps. Needs root. Empty when done, or when `node` is another
/// device, a virtual one included; else why not.
[[nodiscard]] std::string mapBackButtons(const std::filesystem::path& node);

/// Whether the device behind input node `node` sits on a port the firmware calls fixed
/// (`removable`), as a handheld's built-in controller does; false for a removable or virtual one.
[[nodiscard]] bool fixedPort(const std::filesystem::path& node);

} // namespace opensu::device
