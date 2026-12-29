// theme_catalogue — the interface themes the themes' own repository offers (`catalogue::Entry`):
// what its index is read as, where it is, and the check a downloaded theme passes before it is
// installed.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "catalogue/entry.hpp"
#include "config/interface_style.hpp"

namespace opensu::theme {

/// The repository's files, its index at `/main/index.json` under it.
inline constexpr std::string_view themesRepository =
    "https://raw.githubusercontent.com/SomeoneIsWorking/opensu-themes";

/// The most files a theme may have, and bytes they may come to.
inline constexpr std::size_t themeFilesMost = 64;
inline constexpr std::uint64_t themeBytesMost = std::uint64_t{48} << 20U;

[[nodiscard]] catalogue::Kind themeKind();

/// The interface styles `theme` works in, but for one this openSU does not know; empty where the
/// index does not say.
[[nodiscard]] std::vector<config::InterfaceStyle> stylesOf(const catalogue::Entry& theme);

/// Why the theme `id` in `folder` is not one this openSU shows; empty when it is.
[[nodiscard]] std::string refusalOf(const std::filesystem::path& folder, const std::string& id);

} // namespace opensu::theme
