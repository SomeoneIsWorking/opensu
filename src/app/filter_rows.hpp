// filter_rows — the rows of `library::GameFilter`: where a game is installed, its store or console,
// its tag, favourites, and on the shelf the hidden games. The Filter and layout panel, Settings ›
// Library and an automatic folder's page show these.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "library/game_filter.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

// Quick settings keeps a pinned row by its id, so these three are never renamed.
inline constexpr std::string_view filterWhereId = "installedOnly";
inline constexpr std::string_view filterHiddenId = "hiddenOnly";
inline constexpr std::string_view filterSourceId = "source";
inline constexpr std::string_view filterTagId = "filterTag";
inline constexpr std::string_view filterFavouritesId = "filterFavourites";

enum class FilterOf : std::uint8_t { Shelf, Folder };

/// The rows at `filter`, offering `choices`; only the shelf's have the hidden games.
[[nodiscard]] std::vector<ui::SettingsRow>
filterRows(const library::GameFilter& filter, const library::FilterChoices& choices, FilterOf of);

/// Moves the value of row `id` `step` places on; false when it is not one of these rows.
bool stepFilter(library::GameFilter& filter, const library::FilterChoices& choices,
                std::string_view id, int step);

} // namespace opensu::app
