// wall_places — what Wall's sidebar lists: Home, Library, the folders, the consoles and the stores
// each under one entry that opens them, and Settings at its foot. Pure.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "home_style.hpp"
#include "icon_catalogue.hpp"

namespace opensu::ui {

struct WallPlace {
    /// Names it across a change of the list.
    std::string id;
    std::string label;
    /// How many games it holds, empty where it does not say.
    std::string count{};
    HomeStyle::Press press{};
    std::optional<Icon> icon{};
    /// The system whose glyph marks it.
    std::string console{};
    /// Marked with a menu's three lines.
    bool lines{false};
    /// Opens the places under it in the sidebar.
    bool group{false};
    /// The group it is under; empty for one that shows in the closed sidebar.
    std::string under{};
    /// Whether it stands at the foot.
    bool foot{false};
};

/// Every place, those under a group after it; with a finger the Guide menu too.
[[nodiscard]] std::vector<WallPlace> wallPlaces(const std::vector<DockTab>& tabs,
                                                const HomeStyle::Places& places, bool touching);
/// The id of the place shown: the outermost folder open in Home or Library when it is listed, else
/// the tab.
[[nodiscard]] std::string wallPlaceShown(const std::vector<WallPlace>& all, const library::Tab& tab,
                                         const HomeStyle::Places& places);

/// What the line over the covers says of where they are from.
struct WallTitle {
    std::string place;
    std::string filter;

    bool operator==(const WallTitle&) const = default;
};
/// From the breadcrumb trail; nothing for a page's own.
[[nodiscard]] std::optional<WallTitle> wallTitle(const Trail& trail);

/// "1062" as "1,062".
[[nodiscard]] std::string groupedCount(std::size_t number);

} // namespace opensu::ui
