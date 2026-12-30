// home_shelf — what Home shows where the player is (`library::ShelfBrowser`): the tab's or the open
// folder's games from the library, as the preferences filter, sort and file them, in rows for a
// style that shows rows, with the covers on disk; and what goes with it: the dock's tabs, a style's
// list of folders, the folder's card, the count of games. It follows what it is made of, the
// library, those preferences, the style and the games running, and is built again at most once a
// turn of the loop (`catchUp`); going somewhere builds it at once (`show`). One thread only: the
// loop's.
#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "library/library_query.hpp"
#include "library/shelf.hpp"
#include "library/shelf_rows.hpp"
#include "listed_library.hpp"
#include "observe/follows.hpp"
#include "observe/observable.hpp"
#include "preferences.hpp"
#include "shelf_options.hpp"
#include "ui/home_style.hpp"
#include "ui/shell.hpp"

namespace opensu::app {

class HomeShelf {
  public:
    struct Parts {
        ui::Shell& shell;
        const ListedLibrary& library;
        const Preferences& preferences;
        const ShelfOptions& options;
        /// Where the player is.
        library::ShelfBrowser& browser;
    };
    struct Hooks {
        /// Whether a search narrows the shelf.
        std::function<bool()> searching;
        /// Library's tiles that add to it.
        std::function<std::vector<library::AddTile>()> adds;
        /// Puts the covers on disk on the tiles.
        std::function<void(std::vector<library::ShelfItem>&)> dress;
        /// The games whose artwork is on its way.
        std::function<std::vector<std::string>()> downloading;
    };

    HomeShelf(Parts parts, Hooks hooks);

    /// The games running here and those suspended here, by id, which lead every list.
    void follow(const observe::Observable<std::vector<std::string>>& playing,
                const observe::Observable<std::vector<std::string>>& waiting);

    /// Shows the shelf the browser is on, focusing `focus`.
    void show(std::size_t focus);
    /// Updates the shelf in place if anything it is made of changed since it was built, its focused
    /// tile kept, without replaying the entrance; nothing before the first catalog. Once a turn,
    /// and before anything reads the tiles of a change made this turn.
    void catchUp();

    /// The pages shown flat: the player's, and Library where the style lists its folders.
    [[nodiscard]] library::FlatPages flatPages() const;
    /// The games `folder` lists when it is opened from here, with the covers on disk.
    [[nodiscard]] std::vector<library::Game> inside(const library::Folder& folder) const;
    /// Every tab, as the dock and the places show it.
    [[nodiscard]] std::vector<ui::DockTab> tabs() const;
    /// Library's folders as the filters leave them, and which are open.
    [[nodiscard]] ui::HomeStyle::Places places() const;

  private:
    /// The preferences the shelf is made of, and the shape its covers are chosen for.
    using Chosen = std::tuple<library::ViewOptions, library::SortKey, library::HiddenGames,
                              library::HomeChoices, library::PlayerFolders, artwork::CoverShape>;
    [[nodiscard]] Chosen chosen() const;
    /// Whether the page shown is ordered by Split's own sort.
    [[nodiscard]] bool listSorted(const library::ShelfBrowser& browser) const;
    /// The shelf `browser` is on, in rows for a style that shows it so, with the covers on disk.
    [[nodiscard]] library::RowedShelf shelf(library::ShelfBrowser& browser) const;
    /// The chrome the shelf's title and status show.
    void finish();

    Parts parts_;
    Hooks hooks_;
    /// The games running here, once followed.
    const observe::Observable<std::vector<std::string>>* playing_{nullptr};
    /// The games suspended here, once followed.
    const observe::Observable<std::vector<std::string>>* waiting_{nullptr};
    observe::Follows madeOf_;
};

} // namespace opensu::app
