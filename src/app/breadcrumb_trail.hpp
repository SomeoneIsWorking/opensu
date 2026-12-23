// breadcrumb_trail — the one place the breadcrumb trail is computed from where the shell is: the
// section, the folder open in Library, a search, the filters narrowing the view, an open
// game's details page, the Settings screen's category, the Devices page's tab, and the Downloads
// and Now playing pages.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "library/library_query.hpp"
#include "library/sections.hpp"
#include "library/shelf.hpp"
#include "ui/breadcrumbs.hpp"

namespace opensu::app {

/// Where the shell is.
struct TrailState {
    library::Tab tab{};
    /// A folder tab's folder name.
    std::string tabName{};
    /// The folders open, outermost first.
    std::vector<library::Folder> folders;
    /// The search whose results are showing; empty for none.
    std::string search;
    /// What narrows the view, as the player reads it ("Installed").
    std::vector<std::string> filters;
    /// The title of the game whose details page is open; empty for none.
    std::string game;
    /// That game's Workshop is open, and the title of the item open over it (empty for none).
    bool workshop{false};
    std::string workshopItem;
    /// That game's achievements are open.
    bool achievements{false};
    /// The category on show while the Settings screen is open, then each page open over it,
    /// joined by " › "; empty when it is not.
    std::string settings;
    /// The tab on show while the Devices page is open; empty when it is not.
    std::string devices;
    /// The Install games page of a paired device is open over it.
    bool installGames{false};
    /// The Downloads page is open.
    bool downloads{false};
    /// The Downloads page shows its Updates tab.
    bool updates{false};
    /// The Now playing page is open.
    bool nowPlaying{false};
    /// The Giveaways screen is open, and the title of the offer whose details are open over it
    /// (empty for none).
    bool giveaways{false};
    /// The Friends screen is open, and the friend whose page is open over it (empty for none).
    bool friends{false};
    std::string friendName;
    std::string offer;
};

/// The trail for `state`, first level first: the section, its folders, the search, the filters, the
/// game. The Settings screen and the Devices page replace them all: "Settings" or "Devices", then
/// the category or tab; the Downloads and Now playing pages are their name alone; Giveaways is
/// Library, then "Giveaways" and the offer.
[[nodiscard]] ui::Trail trailOf(const TrailState& state);

/// The filters of `options` as the player reads them. `sources` names each source filter.
[[nodiscard]] std::vector<std::string> filtersOf(const library::ViewOptions& options,
                                                 const std::vector<library::SourceChoice>& sources);

} // namespace opensu::app
