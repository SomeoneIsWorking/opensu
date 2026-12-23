#include "breadcrumb_trail.hpp"

#include <algorithm>
#include <string_view>

namespace opensu::app {
namespace {

std::string tabLabel(const TrailState& state) {
    return state.tab.section == library::Section::Folder
               ? state.tabName
               : std::string{library::label(state.tab.section)};
}

} // namespace

ui::Trail trailOf(const TrailState& state) {
    ui::Trail trail;
    if (state.downloads) {
        trail.push_back(ui::Crumb{"Downloads", ui::CrumbKind::Page});
        if (state.updates) {
            trail.push_back(ui::Crumb{"Updates", ui::CrumbKind::Page});
        }
        return trail;
    }
    if (state.nowPlaying) {
        trail.push_back(ui::Crumb{"Now playing", ui::CrumbKind::Page});
        return trail;
    }
    if (!state.devices.empty()) {
        trail.push_back(ui::Crumb{"Devices", ui::CrumbKind::Devices});
        trail.push_back(ui::Crumb{state.devices, ui::CrumbKind::Page});
        if (state.installGames) {
            trail.push_back(ui::Crumb{"Install games", ui::CrumbKind::Page});
        }
        return trail;
    }
    if (!state.settings.empty()) {
        trail.push_back(ui::Crumb{"Settings", ui::CrumbKind::Settings});
        // A page open over a category is a level of its own.
        constexpr std::string_view between = " › ";
        std::string_view rest = state.settings;
        while (!rest.empty()) {
            const std::size_t end = rest.find(between);
            trail.push_back(ui::Crumb{std::string{rest.substr(0, end)}, ui::CrumbKind::Page});
            rest = end == std::string_view::npos ? std::string_view{}
                                                 : rest.substr(end + between.size());
        }
        return trail;
    }
    if (state.friends) {
        trail.push_back(ui::Crumb{std::string{library::label(library::Section::Library)},
                                  ui::CrumbKind::Section, library::Tab{library::Section::Library}});
        trail.push_back(ui::Crumb{std::string{library::Place{library::PlaceKind::Friends}.name()},
                                  ui::CrumbKind::Page});
        if (!state.friendName.empty()) {
            trail.push_back(ui::Crumb{state.friendName, ui::CrumbKind::Page});
        }
        return trail;
    }
    if (state.giveaways) {
        trail.push_back(ui::Crumb{std::string{library::label(library::Section::Library)},
                                  ui::CrumbKind::Section, library::Tab{library::Section::Library}});
        trail.push_back(ui::Crumb{std::string{library::Place{library::PlaceKind::Giveaways}.name()},
                                  ui::CrumbKind::Page});
        if (!state.offer.empty()) {
            trail.push_back(ui::Crumb{state.offer, ui::CrumbKind::Page});
        }
        return trail;
    }
    trail.push_back(ui::Crumb{tabLabel(state), ui::CrumbKind::Section, state.tab});
    for (std::size_t depth = 0; depth < state.folders.size(); ++depth) {
        trail.push_back(ui::Crumb{.label = library::name(state.folders[depth]),
                                  .kind = ui::CrumbKind::Folder,
                                  .depth = depth + 1});
    }
    if (!state.search.empty()) {
        trail.push_back(ui::Crumb{"Search \"" + state.search + "\"", ui::CrumbKind::Search});
    }
    for (const std::string& filter : state.filters) {
        trail.push_back(ui::Crumb{filter, ui::CrumbKind::Filter});
    }
    if (!state.game.empty()) {
        trail.push_back(ui::Crumb{state.game, ui::CrumbKind::Game});
        if (state.achievements) {
            trail.push_back(ui::Crumb{"Achievements", ui::CrumbKind::Page});
        }
        if (state.workshop) {
            trail.push_back(ui::Crumb{"Workshop", ui::CrumbKind::Page});
        }
        if (!state.workshopItem.empty()) {
            trail.push_back(ui::Crumb{state.workshopItem, ui::CrumbKind::Page});
        }
    }
    return trail;
}

std::vector<std::string> filtersOf(const library::ViewOptions& options,
                                   const std::vector<library::SourceChoice>& sources) {
    std::vector<std::string> filters;
    if (!options.source.empty()) {
        const auto named = std::ranges::find(sources, options.source, &library::SourceChoice::key);
        filters.push_back(named == sources.end() ? options.source : named->label);
    }
    if (options.installedOnly) {
        filters.emplace_back("Installed");
    }
    if (options.hiddenOnly) {
        filters.emplace_back("Hidden");
    }
    return filters;
}

} // namespace opensu::app
