#include "home_places.hpp"

#include <algorithm>
#include <utility>
#include <variant>

namespace opensu::ui {
namespace {

using Kind = HomeStyle::Press::Kind;

constexpr std::string_view consolesId = "consoles";
constexpr std::string_view storesId = "stores";
constexpr std::string_view everyGame = "All games";

std::string idOf(const library::Folder& folder) {
    return library::key(folder);
}

HomePlace tabPlace(const DockTab& tab) {
    HomePlace place{.id = library::key(tab.tab), .label = tab.label, .press = {Kind::Tab, tab.tab}};
    switch (tab.tab.section) {
    case library::Section::Home:
        place.icon = Icon::House;
        break;
    case library::Section::Library:
        place.icon = Icon::Books;
        break;
    case library::Section::Folder:
        place.icon = folderIcon(tab.icon);
        break;
    }
    return place;
}

HomePlace folderPlace(const library::Folder& folder, std::size_t games) {
    HomePlace place{.id = idOf(folder),
                    .label = library::name(folder),
                    .count = groupedCount(games),
                    .press = {.kind = Kind::Folder, .folder = folder}};
    if (const auto* own = std::get_if<library::FolderTile>(&folder)) {
        place.icon = folderIcon(own->icon);
    } else if (const auto* console = std::get_if<library::Console>(&folder)) {
        place.console = console->system;
        place.under = consolesId;
    } else {
        const auto& launcher = std::get<library::Launcher>(folder);
        place.icon = launcher.source == library::Source::Own ? systemIcon(launcher.wine)
                                                             : iconFor(launcher.source);
        place.under = storesId;
    }
    return place;
}

} // namespace

std::vector<HomePlace> homePlaces(const std::vector<DockTab>& tabs, const HomeStyle::Places& places,
                                  bool touching) {
    std::vector<HomePlace> out;
    out.reserve(tabs.size() + places.folders.size() + 4);
    for (const DockTab& tab : tabs) {
        out.push_back(tabPlace(tab));
    }
    std::vector<HomePlace> consoles;
    std::vector<HomePlace> stores;
    for (const library::Folder& folder : places.folders) {
        const std::size_t games = std::visit(
            [](const auto& each) {
                return each.games;
            },
            folder);
        HomePlace place = folderPlace(folder, games);
        if (place.under == consolesId) {
            consoles.push_back(std::move(place));
        } else if (place.under == storesId) {
            stores.push_back(std::move(place));
        } else if (const auto tab = std::ranges::find(out, place.id, &HomePlace::id);
                   tab != out.end()) {
            tab->count = place.count;
        } else {
            out.push_back(std::move(place));
        }
    }
    const auto group = [&out](std::string_view id, std::string label, Icon icon,
                              std::vector<HomePlace> under) {
        if (!under.empty()) {
            out.push_back({.id = std::string{id},
                           .label = std::move(label),
                           .press = {Kind::Nothing},
                           .icon = icon,
                           .group = true});
            std::ranges::move(under, std::back_inserter(out));
        }
    };
    group(consolesId, "Consoles", Icon::QuickGamepad, std::move(consoles));
    group(storesId, "Stores", Icon::Store, std::move(stores));
    if (touching) {
        out.push_back({.id = "guide",
                       .label = "Guide menu",
                       .press = {Kind::Guide},
                       .lines = true,
                       .foot = true});
    }
    out.push_back({.id = "settings",
                   .label = "Settings",
                   .press = {Kind::Settings},
                   .icon = Icon::Gear,
                   .foot = true});
    return out;
}

std::string homePlaceShown(const std::vector<HomePlace>& all, const library::Tab& tab,
                           const HomeStyle::Places& places) {
    if (tab.section != library::Section::Folder && !places.open.empty()) {
        std::string id = idOf(places.open.front());
        if (std::ranges::find(all, id, &HomePlace::id) != all.end()) {
            return id;
        }
    }
    return library::key(tab);
}

bool atTopOf(const HomePlace& place, const library::Tab& tab, const HomeStyle::Places& places,
             bool searching) {
    const bool folder = tab.section != library::Section::Folder && !places.open.empty() &&
                        place.press.kind == Kind::Folder;
    return !searching && places.open.size() == (folder ? 1U : 0U);
}

std::optional<PlaceTitle> placeTitle(const Trail& trail) {
    if (trail.empty() || trail.front().kind != CrumbKind::Section ||
        std::ranges::find(trail, CrumbKind::Page, &Crumb::kind) != trail.end()) {
        return std::nullopt;
    }
    PlaceTitle title;
    for (const Crumb& crumb : trail) {
        if (crumb.kind == CrumbKind::Section) {
            title.place = crumb.tab.section == library::Section::Library ? std::string{everyGame}
                                                                         : crumb.label;
        } else if (crumb.kind == CrumbKind::Folder || crumb.kind == CrumbKind::Search) {
            title.place = crumb.label;
        } else if (crumb.kind == CrumbKind::Filter) {
            title.filter = crumb.label;
        }
    }
    return title;
}

std::string groupedCount(std::size_t number) {
    std::string digits = std::to_string(number);
    for (std::size_t at = digits.size(); at > 3; at -= 3) {
        digits.insert(at - 3, ",");
    }
    return digits;
}

} // namespace opensu::ui
