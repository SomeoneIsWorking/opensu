// message_notices_choice — what a friend's new message shows (Settings › Notifications › Friends'
// messages), and how the settings file spells it.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace opensu::settings {

enum class MessageNoticesChoice : std::uint8_t {
    Off,
    /// Who wrote, and not what.
    Name,
    Text,
};

inline constexpr std::array allMessageNoticesChoices{
    MessageNoticesChoice::Off, MessageNoticesChoice::Name, MessageNoticesChoice::Text};

/// The choice as the settings file spells it: "off", "name", "text".
[[nodiscard]] std::string_view key(MessageNoticesChoice choice) noexcept;

/// The choice a spelling names, or nothing.
[[nodiscard]] std::optional<MessageNoticesChoice>
messageNoticesChoiceOf(std::string_view spelling) noexcept;

/// The choice as the player reads it.
[[nodiscard]] std::string_view label(MessageNoticesChoice choice) noexcept;

} // namespace opensu::settings
