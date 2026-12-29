// showcase — the Showcase home style: the focused game's wide art over the top of the screen with
// its name and what is known of it on it, and the shelf in rows of covers under it.
// The sections and the status stand along the top in place of the shell's bars. The scene is dark
// in every theme but a light one that asks for light art (`theme::Home::lightArt`).
//
// The focus is on a cover, or above the rows on a section; the cover it came from stays the one
// shown. A on a cover opens the game's details.
#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/image_loader.hpp"
#include "gpu2d/ui/typesetter.hpp"

#include "button_glyph.hpp"
#include "console_art.hpp"
#include "cover_painter.hpp"
#include "home_style.hpp"
#include "night_colours.hpp"
#include "scene_art.hpp"
#include "script_art.hpp"
#include "showcase_layout.hpp"
#include "showcase_words.hpp"
#include "status_line.hpp"
#include "tile_motion.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

class Showcase final : public HomeStyle {
  public:
    Showcase(const ShelfTiles& shelf, gpu2d::ui::Typesetter& text, IconAtlas& icons,
             ConsoleArt& consoleArt, gpu2d::ImageLoader& images, ScriptArt& scriptArt,
             const input::Prompts& prompts);
    ~Showcase() override = default;
    Showcase(const Showcase&) = delete;
    Showcase& operator=(const Showcase&) = delete;
    Showcase(Showcase&&) = delete;
    Showcase& operator=(Showcase&&) = delete;

    /// How large the covers are, on iiSU's icon size scale.
    void setIconSize(int level);

    // HomeStyle.
    void setFrame(const Frame& frame) override;
    void setTheme(const theme::InterfaceTheme& tokens) override;
    void setCoverBehind(config::CoverBehind behind) override;
    void recolour(const theme::Palette& palette) override;
    void setSection(const library::Tab& tab) override;
    void setTabs(const std::vector<DockTab>& tabs) override;
    void setStatus(const Status& status) override;
    void setTrail(const Trail& trail) override;
    void setTouch(const Touch& touch) override;
    [[nodiscard]] bool drawsBars() const override {
        return true;
    }
    [[nodiscard]] bool settingsAmongTabs() const override {
        return true;
    }
    [[nodiscard]] bool showsRows() const override {
        return true;
    }
    void shelfSet(std::size_t focus) override;
    void shelfUpdated(std::size_t focus, bool first) override;
    void picturesLanded() override {
        ++revision_;
    }
    [[nodiscard]] TileWindow artWindow() const override;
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

    // CellGrid::Cells. A spot past the tiles is a section.
    bool move(gpu2d::ui::Direction direction) override;
    bool focus(std::size_t index) override;
    bool turn(std::size_t /*page*/) override {
        return false;
    }
    /// The wheel moves a line at a time.
    bool step(int steps) override;
    [[nodiscard]] bool takesDrag(Point /*by*/) const override {
        return true;
    }
    /// Across, the line under the finger follows it; down, the lines step.
    bool drag(Point by) override;
    bool release(Point velocity) override;
    [[nodiscard]] std::optional<gpu2d::ui::CellGrid::Spot> at(Point at) const override;
    void paint(gpu2d::ui::Painter& painter, const gpu2d::Rect& frame) override;
    void print(gpu2d::ui::PrintContext& context) const override;

    [[nodiscard]] const ShowcaseLayout& layout() const noexcept {
        return layout_;
    }

  private:
    enum class Zone : std::uint8_t { Sections, Rows };
    /// How far a line is scrolled, in covers, and the cover last focused in it.
    struct LineState {
        /// The row's id and the line's place in the row, which it keeps across an update.
        std::string id;
        motion::VisualIndexEaser scroll{};
        std::size_t column{};
    };
    /// A control where it stands.
    struct Placed {
        ShowcaseControl control;
        Rect rect;
    };

    /// A section's pill.
    struct Pill {
        Colour fill{};
        Colour words{};
    };

    void relayout();
    void placeArt();
    [[nodiscard]] std::size_t line() const noexcept {
        return layout_.lineOf(focus_);
    }
    [[nodiscard]] std::size_t columnOf(std::size_t index) const noexcept;
    /// Focuses tile `index`, its line going to the focus's height unless `still`.
    void focusOn(std::size_t index, bool still);
    /// The focus and its line there at once.
    void restOn(std::size_t index);
    void aimLine(std::size_t line);
    /// Moves to the line `by` lines on; reports whether there is one.
    bool moveLine(int by);
    void enter(Zone zone, std::size_t control);
    [[nodiscard]] std::vector<ShowcaseControl> sections() const;
    [[nodiscard]] std::size_t chosenSection() const;
    [[nodiscard]] float sinceMs(Clock::time_point then) const noexcept;
    [[nodiscard]] double seconds() const noexcept;
    /// Whether anything moves of itself, so every frame differs.
    [[nodiscard]] bool animating() const;

    [[nodiscard]] StatusLine statusLine() const;
    [[nodiscard]] float statusLeft() const;
    /// The sections with, at their ends, the buttons that step through them.
    struct SectionBar {
        std::vector<Placed> sections;
        /// What of the line the sections may show in.
        Rect room;
        /// The buttons' places, empty while the device in use has none for it.
        Rect previous;
        Rect next;
    };
    [[nodiscard]] SectionBar sectionBar() const;
    /// Every tile of `line` in or near view, where it stands.
    struct Cover {
        std::size_t index{};
        Rect rect;
    };
    [[nodiscard]] std::vector<Cover> coversOf(std::size_t line) const;
    /// How far tile `index` has grown to the focused size, 0 to 1.
    [[nodiscard]] float grown(std::size_t index) const noexcept;
    /// The columns of `line` in or near view.
    [[nodiscard]] SlotRange columnsInView(std::size_t line) const;

    /// The ground over `band`, as much of it at the band's corners as `shares` says: the top ones
    /// left to right, then the bottom ones.
    void paintShade(Canvas& canvas, const gpu2d::Rect& band,
                    const std::array<float, 4>& shares) const;
    /// A layer of the theme's script.
    void paintScript(Canvas& canvas, theme::ScriptLayer layer, float alpha);
    void paintShades(Canvas& canvas, float alpha) const;
    void paintRows(Canvas& canvas, float alpha);
    void paintCover(Canvas& canvas, const Cover& cover, float alpha);
    /// The cover's name under it.
    void paintUnder(Canvas& canvas, const Cover& cover, float alpha) const;
    void paintOutline(Canvas& canvas, const RoundRect& shape, float alpha) const;
    void paintName(Canvas& canvas, float alpha) const;
    void paintFacts(Canvas& canvas, float alpha) const;
    void paintSections(Canvas& canvas, float alpha);
    void paintStatus(Canvas& canvas, float alpha) const;
    /// What the shelf is filtered by, at the far end of the first line's title.
    void paintFilter(Canvas& canvas, float alpha) const;
    /// A control's icon or three lines, centred at `centre`.
    void paintMark(Canvas& canvas, const ShowcaseControl& control, Point centre, float size,
                   Colour ink) const;

    gpu2d::ui::Typesetter& text_;
    IconAtlas& icons_;
    const input::Prompts& prompts_;
    ButtonGlyphPainter glyphs_;
    CoverPainter covers_;
    SceneArt art_;
    ScriptArt& scriptArt_;
    theme::Palette palette_;
    int iconLevel_{defaultIconLevel};
    ShowcaseLayout layout_{ShowcaseLayout::Input{}};
    std::vector<LineState> lines_;

    Zone zone_{Zone::Rows};
    std::size_t focus_{};
    /// The tile focused before, which shrinks as `focus_` grows.
    std::size_t before_{};
    /// The section with the focus.
    std::size_t control_{};
    /// Where the lines have eased to.
    motion::VisualIndexEaser at_;

    Clock::time_point now_{Clock::now()};
    Clock::time_point lastTick_{now_};
    Clock::time_point focusAt_{};
    std::optional<Clock::time_point> pressAt_;

    enum class Held : std::uint8_t { Nothing, Undecided, Across, Down };
    Held held_{Held::Nothing};
    std::size_t heldLine_{};
    /// The drag down not yet a line's.
    float heldDown_{};

    Frame frame_;
    NightColours colours_;
    bool lightArt_{false};
    theme::Showcase look_;
    /// The focused cover's outline when the theme has it in its accent.
    Colour ring_{};
    /// The section shown and the one with the focus.
    Pill chosen_;
    Pill focused_;
    std::vector<DockTab> tabs_;
    library::Tab tab_{};
    Status status_;
    std::string filter_;
    Touch touch_;
    /// Counts what was set, so a still frame prints as the last.
    std::uint64_t revision_{0};
};

} // namespace opensu::ui
