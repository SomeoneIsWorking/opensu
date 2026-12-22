// cover_behind — what stands behind a cover of another shape than its tile, as the player chose.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace opensu::config {

enum class CoverBehind : std::uint8_t {
    /// The tile's own plain card.
    Plain,
    /// A faint enlarged copy of the cover.
    Blurred,
};

inline constexpr std::array allCoverBehinds{CoverBehind::Plain, CoverBehind::Blurred};

/// The choice as the settings file spells it: "plain", "blurred".
[[nodiscard]] std::string_view key(CoverBehind behind) noexcept;
[[nodiscard]] std::optional<CoverBehind> coverBehindOf(std::string_view text) noexcept;
[[nodiscard]] std::string_view label(CoverBehind behind) noexcept;

} // namespace opensu::config
