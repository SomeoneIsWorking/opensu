// split — the Split home style: a list of names at the left, by letter when it stands by name, and
// beside it the page of the game with the focus: its wide art, cover, buttons, what is known of it
// and its other versions. On a tall window the page stands over the list. The words are white on a
// dark ground in every theme.
//
// Left from the list, or A on the place's name over it, opens the Guide menu, which has the places.
// What a page says beyond its tile is asked for through `asks` and taken from the facts it
// follows.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/image_loader.hpp"
#include "gpu2d/ui/typesetter.hpp"

#include "observe/observable.hpp"

#include "console_art.hpp"
#include "cover_painter.hpp"
#include "cover_wall.hpp"
#include "game_page_facts.hpp"
#include "home_places.hpp"
#include "home_style.hpp"
#include "night_colours.hpp"
#include "place_mark.hpp"
#include "scene_art.hpp"
#include "screen_images.hpp"
#include "showcase_words.hpp"
#include "split_layout.hpp"
#include "status_line.hpp"
#include "tile_motion.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

class Split final : public HomeStyle {
  public:
    Split(const ShelfTiles& shelf, gpu2d::ui::Typesetter& text, IconAtlas& icons,
          ConsoleArt& consoleArt, gpu2d::ImageLoader& images);
    ~Split() override = default;
    Split(const Split&) = delete;
    Split& operator=(const Split&) = delete;
    Split(Split&&) = delete;
    Split& operator=(Split&&) = delete;

    /// The game the page is about, for whoever finds out the rest of it.
    [[nodiscard]] const observe::Observable<PageAsk>& asks() const noexcept {
        return asks_;
    }
    /// Says on the page what `facts` holds from now on.
    void follow(const observe::Observable<GamePageFacts>& facts);

    // HomeStyle.
    void setFrame(const Frame& frame) override;
    void setTheme(const theme::InterfaceTheme& tokens) override;
    void setCoverBehind(config::CoverBehind behind) override;
    void recolour(const theme::Palette& palette) override;
    void setSection(const library::Tab& /*tab*/) override {
    }
    void setPlaces(const Places& places) override;
    void setTrail(const Trail& trail) override;
    void setStatus(const Status& status) override;
    void setTouch(const Touch& touch) override;
    [[nodiscard]] bool drawsBars() const override {
        return true;
    }
    [[nodiscard]] bool listsFolders() const override {
        return true;
    }
    [[nodiscard]] bool menuAtLeft() const override;
    void shelfSet(std::size_t focus) override;
    void shelfUpdated(std::size_t focus, bool first) override;
    void picturesLanded() override {
        ++revision_;
    }
    /// The focused tile and those beside it: the list draws small pictures of its own.
    [[nodiscard]] TileWindow artWindow() const override;
    [[nodiscard]] TileWindow tilesSeen() const override;
    [[nodiscard]] std::vector<std::size_t> wideArtWanted() const override;
    [[nodiscard]] artwork::WideArt wideArt() const override;
    [[nodiscard]] artwork::CoverShape coverShape() const override {
        return artwork::CoverShape::Portrait;
    }
    [[nodiscard]] std::size_t focusIndex() const override {
        return focus_;
    }
    bool focusTile(std::size_t index) override;
    [[nodiscard]] Press pressed() const override;
    bool back() override;
    [[nodiscard]] bool isTile(std::size_t index) const override {
        return index < tiles().size();
    }
    bool leap(int by) override;
    void holdAt(Point at) override;
    void pressFocused() override;
    void showPageControls(bool /*shown*/) override {
    }
    void tick(Clock::time_point now) override;
    void settle() override;
    [[nodiscard]] std::string pillTitle() const override {
        return {};
    }
    [[nodiscard]] int page() const override {
        return 0;
    }
    [[nodiscard]] int pageCount() const override {
        return 1;
    }

    // CellGrid::Cells. A spot past the tiles is one of `spots`.
    bool move(gpu2d::ui::Direction direction) override;
    /// A pointer lights a name; its press shows the game, and the next one plays it.
    bool focus(std::size_t index) override;
    bool turn(std::size_t /*page*/) override {
        return false;
    }
    bool step(int steps) override;
    [[nodiscard]] bool takesDrag(Point by) const override;
    bool drag(Point by) override;
    bool release(Point velocity) override;
    [[nodiscard]] std::optional<gpu2d::ui::CellGrid::Spot> at(Point at) const override;
    void paint(gpu2d::ui::Painter& painter, const gpu2d::Rect& frame) override;
    void print(gpu2d::ui::PrintContext& context) const override;

    [[nodiscard]] const SplitLayout& layout() const noexcept {
        return layout_;
    }

  private:
    enum class Zone : std::uint8_t { List, Header, Buttons, Versions, Inside };
    enum class HeaderControl : std::uint8_t { Back, Place, Sort, Search };
    /// A spot past the tiles.
    struct Control {
        Zone zone{};
        std::size_t index{};

        bool operator==(const Control&) const = default;
    };
    struct PlacedHeader {
        HeaderControl control{};
        Rect rect;
    };
    struct PlacedButton {
        ShowcaseControl control;
        Rect rect;
    };
    /// Another version, or the last that says how many more there are.
    struct PlacedVersion {
        Press press;
        std::string name{};
        std::string note{};
        bool installed{false};
        Rect rect{};
    };

    void relayout();
    void lettersChanged();
    void restOn(std::size_t index);
    void focusOn(std::size_t index);
    /// Asks what the page says of the focused game; it answers at once with what it knows.
    void ask();
    void enter(Zone zone, std::size_t index = 0);
    /// Keeps the focus on the page while what stands there changes; to the list when its control
    /// went.
    void stayOnPage();
    [[nodiscard]] std::size_t& indexIn(Zone zone) noexcept;
    [[nodiscard]] std::size_t countIn(Zone zone) const;
    /// Along the page's or the header's controls; false past their last.
    bool along(int by);
    bool moveInList(gpu2d::ui::Direction direction);
    bool moveInHeader(gpu2d::ui::Direction direction);
    bool moveOnPage(gpu2d::ui::Direction direction);
    bool moveInside(gpu2d::ui::Direction direction);
    /// Whether the page is a folder's, its games' covers filling it.
    [[nodiscard]] bool showsInside() const noexcept {
        return !facts_.inside.empty();
    }
    /// The middle of the line over the covers, and where they stand.
    [[nodiscard]] float insideHead() const noexcept;
    [[nodiscard]] Rect insidePlace() const noexcept;
    [[nodiscard]] CoverWall insideWall() const;
    void wantInside();
    /// Every control on the screen, in the order `at` counts them.
    [[nodiscard]] std::vector<Control> controls() const;
    /// The name the pointer's press under way is on; nothing for a button's.
    [[nodiscard]] std::optional<std::size_t> pressedName() const noexcept {
        return pointedAt_ == now_ ? pointed_ : std::nullopt;
    }

    [[nodiscard]] double seconds() const noexcept;
    [[nodiscard]] bool animating() const;
    [[nodiscard]] int thumbSide() const noexcept;
    void wantThumbs();

    [[nodiscard]] std::vector<HeaderControl> headerControls() const;
    [[nodiscard]] std::vector<PlacedHeader> placedHeader() const;
    [[nodiscard]] std::vector<PlacedButton> placedButtons() const;
    [[nodiscard]] std::vector<PlacedVersion> placedVersions() const;
    [[nodiscard]] StatusLine statusLine() const;

    void paintHeader(Canvas& canvas, float alpha) const;
    void paintRow(Canvas& canvas, const Rect& row, bool focused, bool chosen, float alpha) const;
    void paintNames(Canvas& canvas, float alpha) const;
    void paintThumb(Canvas& canvas, const Tile& tile, const Rect& box, Colour ink,
                    float alpha) const;
    void paintPage(Canvas& canvas, float alpha);
    void paintTitle(Canvas& canvas, const Tile& tile, float alpha) const;
    void paintButtons(Canvas& canvas, float alpha) const;
    void paintStats(Canvas& canvas, const Tile& tile, float alpha) const;
    void paintVersions(Canvas& canvas, float alpha) const;
    void paintInsideHead(Canvas& canvas, const Tile& tile, float alpha) const;
    void paintInside(Canvas& canvas, float alpha) const;
    void paintRing(Canvas& canvas, const RoundRect& shape, float alpha) const;
    void paintStatus(Canvas& canvas, float alpha) const;

    gpu2d::ui::Typesetter& text_;
    IconAtlas& icons_;
    ConsoleArt& consoleArt_;
    CoverPainter covers_;
    /// The colour and light behind everything, and the art over the page.
    SceneArt ground_;
    SceneArt art_;
    ScreenImages thumbs_;
    /// The covers of a folder's games.
    ScreenImages insides_;
    std::vector<std::filesystem::path> thumbsWanted_;
    SplitLayout layout_{SplitLayout::Input{}};

    Zone zone_{Zone::List};
    std::size_t focus_{};
    std::size_t header_{};
    std::size_t button_{};
    std::size_t version_{};
    std::size_t inside_{};
    /// The name under the pointer, and when it last moved or pressed there.
    std::optional<std::size_t> pointed_;
    Clock::time_point pointedAt_{};
    /// In rows.
    motion::VisualIndexEaser scroll_;
    motion::VisualIndexEaser insideScroll_;
    /// What the finger down began on: the list, a folder's covers, or neither.
    std::optional<Zone> held_;

    Clock::time_point now_{Clock::now()};
    Clock::time_point lastTick_{now_};

    observe::Observable<PageAsk> asks_;
    std::uint64_t shelfShown_{0};
    GamePageFacts facts_;
    observe::Subscription following_;

    Frame frame_;
    NightColours colours_;
    Places places_;
    PlaceTitle title_;
    std::string count_;
    std::vector<std::string> letters_;
    Status status_;
    Touch touch_;
    /// Counts what was set, so a still frame prints as the last.
    std::uint64_t revision_{0};
};

} // namespace opensu::ui
