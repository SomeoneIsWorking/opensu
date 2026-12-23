// interface_style — the interface's styles: whole ways of showing the library, which the player
// chooses between, apart from the interface theme's colours, type and sounds.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace opensu::config {

enum class InterfaceStyle : std::uint8_t {
    /// iiSU's: tiles in a grid or a list, a dock below, a bar above.
    Iisu,
    /// The focused game's wide art over the screen, the games in rows under it.
    Showcase,
    /// Covers from edge to edge, a sidebar of icons beside them.
    Wall,
    /// A list of names, the focused game's own page beside it.
    Split,
};

inline constexpr std::array allInterfaceStyles{InterfaceStyle::Iisu, InterfaceStyle::Showcase,
                                               InterfaceStyle::Wall, InterfaceStyle::Split};

/// The style as the settings file spells it: "iisu", "showcase", "wall", "split".
[[nodiscard]] std::string_view key(InterfaceStyle style) noexcept;
[[nodiscard]] std::optional<InterfaceStyle> interfaceStyleOf(std::string_view text) noexcept;
/// The style's name, and what it does in a few words.
[[nodiscard]] std::string_view label(InterfaceStyle style) noexcept;
[[nodiscard]] std::string_view summary(InterfaceStyle style) noexcept;

} // namespace opensu::config
