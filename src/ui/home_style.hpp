// home_style — one whole look of the home screen: how the shelf's tiles are laid out, moved
// through and drawn, and which of the shell's bars stand round them. The home screen's
// `gpu2d::ui::CellGrid` moves, points at and draws the style in force through it, and the shell
// and the app read the focus from it whatever the style.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/cell_grid.hpp"

#include "artwork/steamgriddb.hpp"
#include "artwork/wide_art.hpp"
#include "breadcrumbs.hpp"
#include "config/cover_behind.hpp"
#include "device/battery.hpp"
#include "home_dock.hpp"
#include "home_layout.hpp"
#include "library/game.hpp"
#include "library/sections.hpp"
#include "library/shelf.hpp"
#include "paint.hpp"
#include "shelf_tiles.hpp"
#include "theme/interface_theme.hpp"

namespace opensu::ui {

class HomeStyle : public gpu2d::ui::CellGrid::Cells {
  public:
    using Clock = std::chrono::steady_clock;

    /// The window the style fills, its pixels per dp and the room the bars keep at its edges.
    struct Frame {
        int width{};
        int height{};
        float dp{1.0f};
        float topInset{};
        float bottomInset{};
        float leftInset{};
        float rightInset{};
        /// The part of the top and bottom rooms the window's own edges take (a cutout).
        float safeTop{};
        float safeBottom{};
        /// The toolkit's touch slop in pixels and fling time in seconds, and pixels per dp of a
        /// finger's speed.
        float slop{};
        float flingSeconds{};
        float fingerDp{1.0f};
        /// The size of a settings row's label in pixels, which a list of names has too.
        float rowText{};
    };

    /// What the status in the top corner says.
    struct Status {
        std::string clock;
        std::optional<device::BatteryStatus> battery;

        bool operator==(const Status&) const = default;
    };
    /// The controls a finger needs, a style that draws its own bars showing them.
    struct Touch {
        bool touching{false};
        /// Whether there is anywhere to go back to.
        bool back{false};

        bool operator==(const Touch&) const = default;
    };
    /// What a press on the focus does.
    struct Press {
        enum class Kind : std::uint8_t {
            /// Opens the focused tile: a folder, a game's details.
            Tile,
            /// Starts the focused game.
            Play,
            Details,
            Menu,
            /// Goes to `tab`.
            Tab,
            /// Opens `folder` in Library.
            Folder,
            /// Opens the page's layout, sort and filters.
            Sort,
            Settings,
            Search,
            Back,
            /// Opens the Guide menu.
            Guide,
            /// Opens the list of the places under `group`.
            Group,
            /// Opens the focused game's settings.
            GameSettings,
            /// Puts the focused game in Favourites, or takes it out.
            Favourite,
            /// Starts version `gameId` of the focused game.
            Version,
            /// Opens `folder` on its game `gameId`.
            Inside,
            Nothing,
        };
        Kind kind{Kind::Tile};
        library::Tab tab{};
        std::optional<library::Folder> folder{};
        std::string gameId{};
        std::string group{};

        bool operator==(const Press&) const = default;
    };
    /// Library's folders, for a style that lists them beside the tiles, those open from the tab
    /// inwards, and what the games are sorted by.
    struct Places {
        std::vector<library::Folder> folders{};
        std::vector<library::Folder> open{};
        std::string sort{};
        /// Whether the games stand strictly by name, for a style that marks the letters.
        bool byName{false};

        bool operator==(const Places&) const = default;
    };

    /// The tiles are the shelf's, which every style shares.
    explicit HomeStyle(const ShelfTiles& shelf) noexcept : shelf_{shelf} {
    }
    ~HomeStyle() override = default;
    HomeStyle(const HomeStyle&) = delete;
    HomeStyle& operator=(const HomeStyle&) = delete;
    HomeStyle(HomeStyle&&) = delete;
    HomeStyle& operator=(HomeStyle&&) = delete;

    /// Lays the tiles out again in `frame`.
    virtual void setFrame(const Frame& frame) = 0;
    /// The interface theme everything is drawn in.
    virtual void setTheme(const theme::InterfaceTheme& tokens) = 0;
    /// What stands behind covers of another shape than their tile.
    virtual void setCoverBehind(config::CoverBehind /*behind*/) {
    }
    /// The theme's palette in the focused game's colours, as it changes.
    virtual void recolour(const theme::Palette& /*palette*/) {
    }
    /// The tab the shelf belongs to, and every tab.
    virtual void setSection(const library::Tab& tab) = 0;
    virtual void setTabs(const std::vector<DockTab>& /*tabs*/) {
    }
    virtual void setPlaces(const Places& /*places*/) {
    }
    /// Where the shell is, as the top bar's trail says it.
    virtual void setTrail(const Trail& /*trail*/) {
    }
    virtual void setStatus(const Status& /*status*/) {
    }
    virtual void setTouch(const Touch& /*touch*/) {
    }

    /// Whether the pointer's next moves and presses are a finger's.
    void setFinger(bool finger) noexcept {
        finger_ = finger;
    }

    /// Whether the style draws the sections and the status itself, in place of the shell's bars.
    /// The corner prompts stand over every style, in the room `Frame::bottomInset` says.
    [[nodiscard]] virtual bool drawsBars() const {
        return false;
    }
    /// Whether Settings stands after its last tab, so LB and RB reach it too.
    [[nodiscard]] virtual bool settingsAmongTabs() const {
        return false;
    }
    /// Whether it shows the shelf in rows (`library::visibleRows`).
    [[nodiscard]] virtual bool showsRows() const {
        return false;
    }
    /// Whether it lists Library's folders beside the tiles (`setPlaces`), so Library shows its
    /// games alone.
    [[nodiscard]] virtual bool listsFolders() const {
        return false;
    }
    /// Whether Left from the focus leads to the Guide menu, which stands at the left.
    [[nodiscard]] virtual bool menuAtLeft() const {
        return false;
    }
    /// The shelf was replaced: focuses tile `focus` and plays the entrance.
    virtual void shelfSet(std::size_t focus) = 0;
    /// The shelf changed in place: the focus rests on tile `focus`; `first` for the first tiles an
    /// empty shelf got.
    virtual void shelfUpdated(std::size_t focus, bool first) = 0;
    /// Pictures landed in the image loader, which tiles may draw without naming them.
    virtual void picturesLanded() = 0;
    /// The tiles whose art is wanted now: those near the canvas.
    [[nodiscard]] virtual TileWindow artWindow() const = 0;
    /// The tiles in sight, whose downloads go first; not those of `artWindow` for a style that
    /// draws most of them small, from pictures of its own.
    [[nodiscard]] virtual TileWindow tilesSeen() const {
        return artWindow();
    }
    /// The tiles whose wide art and logo are wanted first, the most wanted first; none for a style
    /// that shows none.
    [[nodiscard]] virtual std::vector<std::size_t> wideArtWanted() const {
        return {};
    }

    /// The shape of a game's tile, which the covers are chosen for.
    [[nodiscard]] virtual artwork::CoverShape coverShape() const {
        return artwork::CoverShape::Square;
    }
    /// Whether the games' wide art is shown, and for how large a screen.
    [[nodiscard]] virtual artwork::WideArt wideArt() const {
        return artwork::WideArt::None;
    }

    /// Where the focus is, which can be a slot past the tiles.
    [[nodiscard]] virtual std::size_t focusIndex() const = 0;
    /// Focuses tile `index`; reports whether it moved.
    virtual bool focusTile(std::size_t index) = 0;
    /// What a press does now.
    [[nodiscard]] virtual Press pressed() const {
        return {};
    }
    /// Back from the style's own controls to the tiles; false when it is on them.
    virtual bool back() {
        return false;
    }
    /// Whether spot `index` is a tile, with a menu of its own.
    [[nodiscard]] virtual bool isTile(std::size_t /*index*/) const {
        return true;
    }
    /// Moves on (1) or back (-1) by a stretch of the tiles, a letter or a screenful; true when the
    /// focus moved.
    virtual bool leap(int /*by*/) {
        return false;
    }
    /// A finger drags from `at`; before each `drag`.
    virtual void holdAt(Point /*at*/) {
    }
    /// Starts the press pulse on the focused tile.
    virtual void pressFocused() = 0;
    /// Whether the controls round the tiles show: not while a page covers them.
    virtual void showPageControls(bool shown) = 0;

    /// Advances motion to `now`.
    virtual void tick(Clock::time_point now) = 0;
    /// Advances past every one-shot motion, for a still frame.
    virtual void settle() = 0;

    /// The title for the top bar's pill; empty where the style draws its own.
    [[nodiscard]] virtual std::string pillTitle() const = 0;
    /// The page shown and how many there are; one for a style without pages.
    [[nodiscard]] virtual int page() const = 0;
    [[nodiscard]] virtual int pageCount() const = 0;

    /// The focused tile, or null for an empty slot.
    [[nodiscard]] const Tile* focusedTile() const;
    /// The focused tile's entry, or null for an empty slot.
    [[nodiscard]] const library::ShelfItem* focusedItem() const;
    /// The focused game, or null when a console or an empty slot has focus.
    [[nodiscard]] const library::Game* focusedGame() const;
    /// The folder the focused tile opens, or nothing for a game or an empty slot.
    [[nodiscard]] std::optional<library::Folder> focusedFolder() const;
    /// The focused place (Giveaways, Friends), or null when another tile has focus.
    [[nodiscard]] const library::Place* focusedPlace() const;
    /// The focused add tile, or null when another tile or an empty slot has focus.
    [[nodiscard]] const library::AddTile* focusedAdd() const;
    /// The title the focused entry shows, empty for an empty slot.
    [[nodiscard]] std::string focusedTitle() const;
    /// The focused entry's title with where else a game is (`whereElse`), or what an empty shelf
    /// says.
    [[nodiscard]] std::string focusedHeading() const;

  protected:
    [[nodiscard]] bool finger() const noexcept {
        return finger_;
    }
    [[nodiscard]] const ShelfTiles& shelf() const noexcept {
        return shelf_;
    }
    [[nodiscard]] const std::vector<Tile>& tiles() const noexcept {
        return shelf_.tiles();
    }

  private:
    const ShelfTiles& shelf_;
    bool finger_{false};
};

} // namespace opensu::ui
