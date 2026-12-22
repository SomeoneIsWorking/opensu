// home_places — the places a home style lists itself: Home, Library, the folders, the consoles and
// the stores each under one entry that opens them, and Settings at the foot; and what is said of
// the place shown. Pure.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "home_style.hpp"
#include "icon_catalogue.hpp"

namespace opensu::ui {

struct HomePlace {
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
    /// Opens the places under it.
    bool group{false};
    /// The group it is under; empty for one of its own.
    std::string under{};
    /// Whether it stands at the foot.
    bool foot{false};
};

/// Every place, those under a group after it; with a finger the Guide menu too.
[[nodiscard]] std::vector<HomePlace> homePlaces(const std::vector<DockTab>& tabs,
                                                const HomeStyle::Places& places, bool touching);
/// The id of the place shown: the outermost folder open in Home or Library when it is listed, else
/// the tab.
[[nodiscard]] std::string homePlaceShown(const std::vector<HomePlace>& all, const library::Tab& tab,
                                         const HomeStyle::Places& places);

/// Whether the games shown are those of `place`, the place shown, itself: no folder in it open and
/// no search.
[[nodiscard]] bool atTopOf(const HomePlace& place, const library::Tab& tab,
                           const HomeStyle::Places& places, bool searching);

/// What is said of where the games shown are from.
struct PlaceTitle {
    std::string place;
    std::string filter;

    bool operator==(const PlaceTitle&) const = default;
};
/// From the breadcrumb trail; nothing for a page's own.
[[nodiscard]] std::optional<PlaceTitle> placeTitle(const Trail& trail);

/// "1062" as "1,062".
[[nodiscard]] std::string groupedCount(std::size_t number);

} // namespace opensu::ui
