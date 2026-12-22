#include "shelf_options.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

#include "config/config.hpp"
#include "config/cover_behind.hpp"
#include "config/interface_style.hpp"
#include "settings/settings.hpp"

namespace opensu::app {
namespace {

template <typename T, std::size_t N> std::vector<T> listOf(const std::array<T, N>& all) {
    return {all.begin(), all.end()};
}

std::string_view homeLayoutLabel(config::HomeMode mode) noexcept {
    switch (mode) {
    case config::HomeMode::Standard:
        return "Scrolling";
    case config::HomeMode::Pages:
        return "Pages";
    case config::HomeMode::Dense:
        return "Dense";
    case config::HomeMode::List:
        return "List";
    case config::HomeMode::Covers:
        return "Covers";
    }
    return "Scrolling";
}

ui::Options sortsAt(library::SortKey chosen) {
    return ui::optionsOf(library::allSortKeys, chosen, [](library::SortKey key) {
        return std::string{library::label(key)};
    });
}

} // namespace

bool ShelfOptions::tiled() const {
    return preferences_.values().interfaceStyle == config::InterfaceStyle::Iisu;
}

bool ShelfOptions::sized() const {
    return tiled() || preferences_.values().interfaceStyle == config::InterfaceStyle::Wall;
}

bool ShelfOptions::listed() const {
    return preferences_.values().interfaceStyle == config::InterfaceStyle::Split;
}

ui::SettingsRow ShelfOptions::style() const {
    ui::SettingsRow row = ui::makeChoice(std::string{optionStyleId}, "Interface style", {},
                                         ui::optionsOf(config::allInterfaceStyles,
                                                       preferences_.values().interfaceStyle,
                                                       [](config::InterfaceStyle style) {
                                                           return std::string{config::label(style)};
                                                       }));
    row.pinnable = false;
    return row;
}

ui::SettingsRow ShelfOptions::picturedStyle() const {
    ui::SettingsRow row = style();
    row.previews = hooks_.previews();
    return row;
}

ui::SettingsRow ShelfOptions::coverBehind(std::string note) const {
    return ui::makeChoice(std::string{optionCoverBehindId}, "Behind covers that do not fit",
                          std::move(note),
                          ui::optionsOf(config::allCoverBehinds, preferences_.values().coverBehind,
                                        [](config::CoverBehind behind) {
                                            return std::string{config::label(behind)};
                                        }));
}

ui::SettingsRow ShelfOptions::layout(std::string note) const {
    return ui::makeChoice(std::string{optionLayoutId}, "Library layout", std::move(note),
                          ui::optionsOf(library::allLibraryModes, preferences_.values().libraryMode,
                                        [](library::LibraryMode mode) {
                                            return std::string{library::label(mode)};
                                        }));
}

ui::SettingsRow ShelfOptions::homeLayout(std::string note) const {
    return ui::makeChoice(
        std::string{optionHomeLayoutId}, "Home layout", std::move(note),
        ui::optionsOf(config::allHomeModes, hooks_.homeMode(), [](config::HomeMode mode) {
            return std::string{homeLayoutLabel(mode)};
        }));
}

ui::SettingsRow ShelfOptions::iconSize(std::string note) const {
    return ui::makeSlider(std::string{optionIconSizeId}, tiled() ? "Icon size" : "Cover size",
                          std::move(note),
                          ui::SliderRange{.level = preferences_.values().iconSize,
                                          .low = settings::minIconSize,
                                          .high = settings::maxIconSize});
}

ui::SettingsRow ShelfOptions::pin(std::string note) const {
    return ui::makeToggle(std::string{optionPinId}, "Pin navigation bar", std::move(note),
                          preferences_.values().pinLibraryDock);
}

ui::SettingsRow ShelfOptions::sort(std::string note) const {
    return ui::makeChoice(std::string{optionSortId}, "Sort by", std::move(note),
                          sortsAt(preferences_.values().view.sort));
}

ui::SettingsRow ShelfOptions::listSort(std::string label, std::string note) const {
    return ui::makeChoice(std::string{optionListSortId}, std::move(label), std::move(note),
                          sortsAt(preferences_.values().listSort));
}

ui::SettingsRow ShelfOptions::source(std::string note) const {
    ui::Options sources;
    for (const library::SourceChoice& choice : hooks_.sourceChoices()) {
        if (choice.key == preferences_.values().view.source) {
            sources.chosen = sources.labels.size();
        }
        sources.labels.push_back(choice.label);
    }
    return ui::makeChoice(std::string{optionSourceId}, "Show", std::move(note), std::move(sources));
}

ui::SettingsRow ShelfOptions::installedFirst(std::string note) const {
    return ui::makeToggle(std::string{optionInstalledFirstId}, "Installed games first",
                          std::move(note), preferences_.values().view.installedFirst);
}

ui::SettingsRow ShelfOptions::installedOnly(std::string note) const {
    return ui::makeToggle(std::string{optionInstalledId}, "Installed games only", std::move(note),
                          preferences_.values().view.installedOnly);
}

ui::SettingsRow ShelfOptions::hiddenOnly(std::string note) const {
    return ui::makeToggle(std::string{optionHiddenId}, "Hidden games only", std::move(note),
                          preferences_.values().view.hiddenOnly);
}

std::vector<ui::SettingsRow> ShelfOptions::rowsFor(library::Section section) const {
    std::vector<ui::SettingsRow> rows;
    rows.push_back(style());
    if (tiled()) {
        rows.push_back(section == library::Section::Home ? homeLayout() : layout());
    }
    if (sized()) {
        rows.push_back(iconSize());
    }
    if (tiled() && section != library::Section::Home) {
        rows.push_back(pin());
    }
    const bool ownSort = listed() && section != library::Section::Home;
    rows.push_back(ownSort ? listSort("Sort by") : sort());
    // By name the letters say where a game is, installed or not.
    if (!ownSort || preferences_.values().listSort != library::SortKey::Name) {
        rows.push_back(installedFirst());
    }
    rows.push_back(source());
    rows.push_back(installedOnly());
    rows.push_back(hiddenOnly());
    return rows;
}

bool ShelfOptions::run(const std::string& id, int step) {
    settings::Settings& values = preferences_.values();
    if (id == optionStyleId) {
        values.interfaceStyle =
            ui::stepped(listOf(config::allInterfaceStyles), values.interfaceStyle, step);
        lookChanged();
    } else if (id == optionCoverBehindId) {
        values.coverBehind = ui::stepped(listOf(config::allCoverBehinds), values.coverBehind, step);
        lookChanged();
    } else if (id == optionLayoutId) {
        values.libraryMode =
            ui::stepped(listOf(library::allLibraryModes), values.libraryMode, step);
        hooks_.applyLayout();
        shelfChanged();
    } else if (id == optionHomeLayoutId) {
        values.homeMode = ui::stepped(listOf(config::allHomeModes), hooks_.homeMode(), step);
        lookChanged();
    } else if (id == optionPinId) {
        values.pinLibraryDock = !values.pinLibraryDock;
        lookChanged();
    } else if (id == optionSortId) {
        values.view.sort = ui::stepped(listOf(library::allSortKeys), values.view.sort, step);
        shelfChanged();
    } else if (id == optionListSortId) {
        values.listSort = ui::stepped(listOf(library::allSortKeys), values.listSort, step);
        shelfChanged();
    } else if (id == optionSourceId) {
        std::vector<std::string> keys;
        for (library::SourceChoice& choice : hooks_.sourceChoices()) {
            keys.push_back(std::move(choice.key));
        }
        if (!keys.empty()) {
            values.view.source = ui::stepped(keys, values.view.source, step);
            shelfChanged();
        }
    } else if (id == optionInstalledFirstId) {
        values.view.installedFirst = !values.view.installedFirst;
        shelfChanged();
    } else if (id == optionInstalledId) {
        values.view.installedOnly = !values.view.installedOnly;
        shelfChanged();
    } else if (id == optionHiddenId) {
        values.view.hiddenOnly = !values.view.hiddenOnly;
        shelfChanged();
    } else {
        return false;
    }
    return true;
}

bool ShelfOptions::setLevel(const std::string& id, int level) {
    if (id != optionIconSizeId) {
        return false;
    }
    settings::Settings& values = preferences_.values();
    const int next = std::clamp(level, settings::minIconSize, settings::maxIconSize);
    if (next != values.iconSize) {
        values.iconSize = next;
        lookChanged();
    }
    return true;
}

void ShelfOptions::shelfChanged() {
    hooks_.reshow();
    preferences_.save();
}

void ShelfOptions::lookChanged() {
    hooks_.applyLayout();
    preferences_.save();
}

} // namespace opensu::app
