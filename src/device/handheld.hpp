// handheld — which handheld this machine is, from its firmware's product name, for what only that
// handheld needs, and whether the kernel presents its built-in controller as one pad.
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

/// Whether input node `node` is a handheld's built-in pad that its kernel driver presents as one
/// device with every button and a motion sensor node of its own (`asus-ally-pad`, the ROG Ally
/// RC71L's); false for another or a virtual one.
[[nodiscard]] bool wholeHandheldPad(const std::filesystem::path& node);

} // namespace opensu::device
