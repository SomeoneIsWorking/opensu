#include "home_shelf.hpp"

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

void HomeShelf::follow(const observe::Observable<std::vector<std::string>>& playing) {
    playing_ = &playing;
    madeOf_.add(playing);
}

HomeShelf::Chosen HomeShelf::chosen() const {
    const settings::Settings& chosen = parts_.preferences.values();
    return {chosen.view, chosen.listSort, chosen.hidden, chosen.home, chosen.folders};
}

library::FlatPages HomeShelf::flatPages() const {
    library::FlatPages flat = parts_.preferences.values().view.flat;
    const std::string library = library::key(library::Tab{library::Section::Library});
    if (parts_.shell.home().listsFolders() && !flat.contains(library)) {
        flat.toggle(library);
    }
    return flat;
}

bool HomeShelf::listSorted() const {
    const library::ShelfBrowser& browser = parts_.browser;
    const bool home = browser.section() == library::Section::Home && !browser.folder();
    return parts_.options.listed() && !home && !hooks_.searching();
}

library::RowedShelf HomeShelf::shelf() const {
    const settings::Settings& chosen = parts_.preferences.values();
    library::ViewOptions view = chosen.view;
    view.flat = flatPages();
    if (listSorted()) {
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
    for (const library::Game& game : games) {
        if (library::runsOnItsHost(game)) {
            running.paired.push_back(game.id);
        }
    }
    const auto shown = [&](auto query) {
        return query(parts_.browser, games, parts_.library.sources(), hooks_.adds(), view,
                     chosen.hidden, chosen.home, chosen.folders, running);
    };
    library::RowedShelf shelf =
        parts_.shell.home().showsRows()
            ? shown(library::visibleRows)
            : library::RowedShelf{.items = shown(library::visibleShelf), .rows = {}};
    hooks_.dress(shelf.items);
    return shelf;
}

void HomeShelf::show(std::size_t focus) {
    library::RowedShelf next = shelf();
    parts_.shell.setShelf(std::move(next), parts_.browser.takeReturn().value_or(focus));
    finish();
}

void HomeShelf::catchUp() {
    if (!madeOf_.stale() || parts_.library.listings() == 0) {
        return;
    }
    library::RowedShelf next = shelf();
    if (const std::optional<std::size_t> slot = parts_.browser.takeReturn()) {
        parts_.shell.setShelf(std::move(next), *slot);
    } else {
        parts_.shell.updateShelf(std::move(next));
    }
    finish();
}

void HomeShelf::finish() {
    ui::Shell& shell = parts_.shell;
    const library::ShelfBrowser& browser = parts_.browser;
    const settings::Settings& chosen = parts_.preferences.values();
    std::vector<ui::DockTab> tabs;
    for (const library::Tab& tab : browser.tabs()) {
        const library::PlayerFolder* folder = chosen.folders.find(tab.folder);
        tabs.push_back(ui::DockTab{
            .tab = tab,
            .icon = folder == nullptr ? "" : folder->icon,
            .label = folder == nullptr ? std::string{library::label(tab.section)} : folder->name});
    }
    shell.setTabs(std::move(tabs));
    if (shell.home().listsFolders()) {
        shell.home().setPlaces(placesListed());
    }
    if (shell.dock().section() != browser.tab()) {
        shell.setSection(browser.tab(), false);
    }
    shell.shelf().setHeader(folderCard());
    shell.shelf().setLibraryLoading(library::anyLoading(parts_.library.sources()));
    shell.setStatus(std::to_string(parts_.library.games().size()) + " games · " +
                    std::to_string(parts_.library.installed()) + " installed" +
                    (library::narrowing(chosen.view) ? " · filtered" : ""));
    shell.shelf().setArtworkDownloading(hooks_.downloading());
    madeOf_.built();
}

ui::HomeStyle::Places HomeShelf::placesListed() const {
    const settings::Settings& chosen = parts_.preferences.values();
    const library::SortKey sort = listSorted() ? chosen.listSort : chosen.view.sort;
    ui::HomeStyle::Places places{.open = parts_.browser.path(),
                                 .sort = std::string{library::label(sort)},
                                 .byName = listSorted() && sort == library::SortKey::Name};
    const library::LibraryView view = library::applyOptions(
        parts_.library.games(), parts_.library.sources(), chosen.view, chosen.hidden);
    for (const library::ShelfItem& item :
         library::libraryShelf(view.games, view.sources, {}, chosen.folders)) {
        if (std::optional<library::Folder> folder = library::folderOf(item)) {
            places.folders.push_back(std::move(*folder));
        }
    }
    return places;
}

std::optional<library::ShelfItem> HomeShelf::folderCard() const {
    const std::optional<library::Folder> folder = parts_.browser.folder();
    if (!folder || hooks_.searching()) {
        return std::nullopt;
    }
    std::vector<library::ShelfItem> card{std::visit(
        [](const auto& opened) {
            return library::ShelfItem{opened};
        },
        *folder)};
    hooks_.dress(card);
    return std::move(card.front());
}

} // namespace opensu::app
