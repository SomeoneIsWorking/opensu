#include "home_shelf.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>
#include <utility>
#include <variant>

namespace opensu::app {

HomeShelf::HomeShelf(Parts parts, Hooks hooks) : parts_{parts}, hooks_{std::move(hooks)} {
    madeOf_.add(parts_.library.changes());
    madeOf_.add(parts_.shell.style());
    madeOf_.add(parts_.preferences.observed(), [this] {
        return chosen();
    });
}

void HomeShelf::follow(const observe::Observable<std::vector<std::string>>& playing,
                       const observe::Observable<std::vector<std::string>>& waiting) {
    playing_ = &playing;
    waiting_ = &waiting;
    madeOf_.add(playing);
    madeOf_.add(waiting);
}

HomeShelf::Chosen HomeShelf::chosen() const {
    const settings::Settings& chosen = parts_.preferences.values();
    return {chosen.view, chosen.listSort, chosen.hidden,
            chosen.home, chosen.folders,  parts_.shell.home().coverShape()};
}

library::FlatPages HomeShelf::flatPages() const {
    library::FlatPages flat = parts_.preferences.values().view.flat;
    const std::string library = library::key(library::Tab{library::Section::Library});
    if (parts_.shell.home().listsFolders() && !flat.contains(library)) {
        flat.toggle(library);
    }
    return flat;
}

bool HomeShelf::listSorted(const library::ShelfBrowser& browser) const {
    const bool home = browser.section() == library::Section::Home && !browser.folder();
    return parts_.options.listed() && !home && !hooks_.searching();
}

library::RowedShelf HomeShelf::shelf(library::ShelfBrowser& browser) const {
    const settings::Settings& chosen = parts_.preferences.values();
    library::ViewOptions view = chosen.view;
    view.flat = flatPages();
    if (listSorted(browser)) {
        view.sort = chosen.listSort;
        // By name every game stands under its letter.
        if (view.sort == library::SortKey::Name) {
            view.banded = false;
            view.installedFirst = false;
        }
    }
    const std::vector<library::Game>& games = parts_.library.games();
    library::RunningGames running;
    if (playing_ != nullptr) {
        running.here = playing_->get();
    }
    if (waiting_ != nullptr) {
        std::ranges::copy(waiting_->get(), std::back_inserter(running.here));
    }
    for (const library::Game& game : games) {
        if (library::runsOnItsHost(game)) {
            running.paired.push_back(game.id);
        }
    }
    const auto shown = [&](auto query) {
        return query(browser, games, parts_.library.sources(), hooks_.adds(), view, chosen.hidden,
                     chosen.home, chosen.folders, running);
    };
    library::RowedShelf shelf =
        parts_.shell.home().showsRows()
            ? shown(library::visibleRows)
            : library::RowedShelf{.items = shown(library::visibleShelf), .rows = {}};
    hooks_.dress(shelf.items);
    if (waiting_ != nullptr) {
        for (library::ShelfItem& item : shelf.items) {
            auto* game = std::get_if<library::Game>(&item);
            if (game != nullptr &&
                std::ranges::find(waiting_->get(), game->id) != waiting_->get().end()) {
                game->seats.suspended = true;
            }
        }
    }
    return shelf;
}

std::vector<library::Game> HomeShelf::inside(const library::Folder& folder) const {
    library::ShelfBrowser there = parts_.browser;
    there.open(folder, 0);
    library::RowedShelf shown = shelf(there);
    std::vector<library::Game> games;
    // A folder with nothing in it leads back out.
    if (const std::optional<library::Folder> open = there.folder();
        !open || library::key(*open) != library::key(folder)) {
        return games;
    }
    for (library::ShelfItem& item : shown.items) {
        if (auto* game = std::get_if<library::Game>(&item)) {
            games.push_back(std::move(*game));
        }
    }
    return games;
}

void HomeShelf::show(std::size_t focus) {
    library::RowedShelf next = shelf(parts_.browser);
    parts_.shell.setShelf(std::move(next), parts_.browser.takeReturn().value_or(focus));
    finish();
}

void HomeShelf::catchUp() {
    if (!madeOf_.stale() || parts_.library.listings() == 0) {
        return;
    }
    library::RowedShelf next = shelf(parts_.browser);
    if (const std::optional<std::size_t> slot = parts_.browser.takeReturn()) {
        parts_.shell.setShelf(std::move(next), *slot);
    } else {
        parts_.shell.updateShelf(std::move(next));
    }
    finish();
}

std::vector<ui::DockTab> HomeShelf::tabs() const {
    const settings::Settings& chosen = parts_.preferences.values();
    std::vector<ui::DockTab> tabs;
    for (const library::Tab& tab : parts_.browser.tabs()) {
        const library::PlayerFolder* folder = chosen.folders.find(tab.folder);
        tabs.push_back(ui::DockTab{
            .tab = tab,
            .icon = folder == nullptr ? "" : folder->icon,
            .label = folder == nullptr ? std::string{library::label(tab.section)} : folder->name});
    }
    return tabs;
}

void HomeShelf::finish() {
    ui::Shell& shell = parts_.shell;
    const library::ShelfBrowser& browser = parts_.browser;
    const settings::Settings& chosen = parts_.preferences.values();
    shell.setTabs(tabs());
    if (shell.home().listsFolders()) {
        shell.home().setPlaces(places());
    }
    if (shell.dock().section() != browser.tab()) {
        shell.setSection(browser.tab(), false);
    }
    shell.shelf().setLibraryLoading(library::anyLoading(parts_.library.sources()));
    shell.setStatus(std::to_string(parts_.library.games().size()) + " games · " +
                    std::to_string(parts_.library.installed()) + " installed" +
                    (library::narrowing(chosen.view) ? " · filtered" : ""));
    shell.shelf().setArtworkDownloading(hooks_.downloading());
    madeOf_.built();
}

ui::HomeStyle::Places HomeShelf::places() const {
    const settings::Settings& chosen = parts_.preferences.values();
    const library::SortKey sort = listSorted(parts_.browser) ? chosen.listSort : chosen.view.sort;
    ui::HomeStyle::Places places{.open = parts_.browser.path(),
                                 .sort = std::string{library::label(sort)},
                                 .byName =
                                     listSorted(parts_.browser) && sort == library::SortKey::Name};
    const library::LibraryView view =
        library::applyOptions(parts_.library.games(), parts_.library.sources(), chosen.view,
                              chosen.hidden, chosen.folders);
    for (const library::ShelfItem& item :
         library::libraryShelf(view.games, view.sources, {}, chosen.folders)) {
        if (std::optional<library::Folder> folder = library::folderOf(item)) {
            places.folders.push_back(std::move(*folder));
        }
    }
    return places;
}

} // namespace opensu::app
