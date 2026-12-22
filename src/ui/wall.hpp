// wall — the Wall home style: covers from edge to edge, scrolling down, over the focused game's
// colours. A sidebar of icons at the left (`WallSidebar`) lists the places and opens to names when
// Left goes into it; one thin line over the covers says where they are from, how many games there
// are, the sort, the battery and the time, and scrolls away with them. The words are white on a
// dark ground in every theme.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/image_loader.hpp"
#include "gpu2d/ui/typesetter.hpp"

#include "console_art.hpp"
#include "cover_painter.hpp"
#include "home_places.hpp"
#include "home_style.hpp"
#include "night_colours.hpp"
#include "scene_art.hpp"
#include "status_line.hpp"
#include "tile_motion.hpp"
#include "vector_icon.hpp"
#include "wall_layout.hpp"
#include "wall_sidebar.hpp"

namespace opensu::ui {

class Wall final : public HomeStyle {
  public:
    Wall(const ShelfTiles& shelf, gpu2d::ui::Typesetter& text, IconAtlas& icons,
         ConsoleArt& consoleArt, gpu2d::ImageLoader& images);
    ~Wall() override = default;
    Wall(const Wall&) = delete;
    Wall& operator=(const Wall&) = delete;
    Wall(Wall&&) = delete;
    Wall& operator=(Wall&&) = delete;

    /// How large the covers are, on iiSU's icon size scale.
    void setIconSize(int level);

    // HomeStyle.
    void setFrame(const Frame& frame) override;
    void setTheme(const theme::InterfaceTheme& tokens) override;
    void setCoverBehind(config::CoverBehind behind) override;
    void recolour(const theme::Palette& palette) override;
    void setSection(const library::Tab& tab) override;
    void setTabs(const std::vector<DockTab>& tabs) override;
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
    void shelfSet(std::size_t focus) override;
    void shelfUpdated(std::size_t focus, bool first) override;
    void picturesLanded() override {
        ++revision_;
    }
    [[nodiscard]] TileWindow artWindow() const override;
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

    // CellGrid::Cells. A spot past the tiles is a control of the line, then a place.
    bool move(gpu2d::ui::Direction direction) override;
    bool focus(std::size_t index) override;
    bool turn(std::size_t /*page*/) override {
        return false;
    }
    /// The wheel moves a row at a time, or a place in the open sidebar.
    bool step(int steps) override;
    [[nodiscard]] bool takesDrag(Point by) const override;
    bool drag(Point by) override;
    bool release(Point velocity) override;
    [[nodiscard]] std::optional<gpu2d::ui::CellGrid::Spot> at(Point at) const override;
    void paint(gpu2d::ui::Painter& painter, const gpu2d::Rect& frame) override;
    void print(gpu2d::ui::PrintContext& context) const override;

    [[nodiscard]] const WallLayout& layout() const noexcept {
        return layout_;
    }

  private:
    enum class Zone : std::uint8_t { Tiles, Line, Sidebar };
    /// What the line over the covers offers.
    enum class LineControl : std::uint8_t { Back, Sidebar, Search, Sort };
    struct Placed {
        LineControl control{};
        /// Its words; none for a mark alone.
        std::string label;
        /// What it takes on the line, and what a pointer hits.
        Rect rect;
        Rect hit;
    };
    /// The line's parts as they stand now.
    struct Line {
        std::vector<Placed> controls;
        float titleX{};
        float titleRoom{};
        float statusX{};
    };

    void relayout();
    void placesChanged();
    void restOn(std::size_t index);
    /// Focuses tile `index`, its row coming into view unless `still`.
    void focusOn(std::size_t index, bool still);
    void enter(Zone zone);
    /// Whether the place shown is there without a folder in it open or a search.
    [[nodiscard]] bool atPlaceTop() const;
    [[nodiscard]] float sinceMs(Clock::time_point then) const noexcept;
    [[nodiscard]] double seconds() const noexcept;
    [[nodiscard]] bool animating() const;
    [[nodiscard]] float grown(std::size_t index) const noexcept;

    [[nodiscard]] std::vector<LineControl> controls() const;
    [[nodiscard]] Line line() const;
    [[nodiscard]] StatusLine statusLine() const;

    void words(Canvas& canvas, std::string_view text, Point start, float size, Colour colour) const;
    void paintLine(Canvas& canvas, float alpha) const;
    void paintControl(Canvas& canvas, const Placed& placed, float alpha) const;
    void paintCovers(Canvas& canvas, float alpha);
    void paintFocused(Canvas& canvas, float alpha);
    void paintCaption(Canvas& canvas, const Tile& tile, const RoundRect& shape, float alpha) const;
    void paintEmpty(Canvas& canvas, float alpha) const;

    gpu2d::ui::Typesetter& text_;
    IconAtlas& icons_;
    CoverPainter covers_;
    SceneArt art_;
    WallSidebar sidebar_;
    WallLayout layout_{WallLayout::Input{}};

    Zone zone_{Zone::Tiles};
    LineControl control_{LineControl::Search};
    std::size_t focus_{};
    /// The tile focused before, which shrinks as `focus_` grows.
    std::size_t before_{};
    /// In rows.
    motion::VisualIndexEaser scroll_;

    Clock::time_point now_{Clock::now()};
    Clock::time_point lastTick_{now_};
    Clock::time_point focusAt_{};
    std::optional<Clock::time_point> pressAt_;
    /// When a press on the covers closed the sidebar.
    Clock::time_point closedAt_{};
    /// Whether the finger down moves the sidebar's list.
    std::optional<bool> holdsSidebar_;

    Frame frame_;
    int iconLevel_{defaultIconLevel};
    NightColours colours_;
    std::vector<DockTab> tabs_;
    library::Tab tab_{};
    Places places_;
    PlaceTitle title_;
    /// Whether a search's results show.
    bool searching_{false};
    std::string count_;
    Status status_;
    Touch touch_;
    /// Counts what was set, so a still frame prints as the last.
    std::uint64_t revision_{0};
};

} // namespace opensu::ui
