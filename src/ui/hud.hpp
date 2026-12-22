// hud — the chrome drawn around the home grid: ground, top bar, corner hints, toast.
//
// The top bar is iiSU's single-screen row (home-grid.md §2.2): the centre title pill (empty on
// Home, the console's name inside one) and the status pill, which holds openSU's launchers'
// badges where iiSU has its bell.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "paint.hpp"

#include "breadcrumb_painter.hpp"
#include "button_glyph.hpp"
#include "corner_hints.hpp"
#include "device/battery.hpp"
#include "dock_metrics.hpp"
#include "glass.hpp"
#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/typesetter.hpp"
#include "interface_theme.hpp"
#include "launcher_badges.hpp"
#include "library/game.hpp"
#include "status_pill.hpp"
#include "top_bar_layout.hpp"
#include "top_bar_metrics.hpp"
#include "touch_button.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

/// Whether the home screen's chrome is dark for the theme's ground (iiSU ya0.e).
[[nodiscard]] bool chromeDark(const theme::Palette& palette) noexcept;
/// The HUD's glass and the ink on it for the theme's palette.
[[nodiscard]] GlassLook glassLook(const theme::Palette& palette) noexcept;

class Hud {
  public:
    using Clock = std::chrono::steady_clock;

    /// How long a toast stays up.
    static constexpr std::chrono::milliseconds toastLifetime{4000};

    /// `device` is which prompts the corner hints draw.
    Hud(const input::Prompts& prompts, gpu2d::ui::Typesetter& text, IconAtlas& icons)
        : text_{text}, icons_{icons}, crumbs_{text}, glyphs_{prompts, text},
          statusPill_{text, icons} {
    }

    /// The window in pixels and its pixels per dp.
    struct Size {
        int width{};
        int height{};
        float dp{1.0f};
        /// Pixels per dp of the display, for what a finger touches.
        float displayDp{1.0f};
        /// Pixels in from each edge the chrome keeps clear of (a cutout, rounded corners).
        gpu2d::ui::Insets safe;
    };
    void setSize(const Size& size) noexcept;
    /// The interface theme the chrome is drawn in.
    void setTheme(const theme::InterfaceTheme& tokens);
    /// The theme's palette in a game's colours (`theme::inGameColours`): the inks are the theme's
    /// still, so of the chrome's layers only the ground is drawn again.
    void recolour(const theme::Palette& palette);

    /// Height the top bar takes from the grid, in pixels (iiSU dl3.i), the safe area's included.
    [[nodiscard]] float topInset() const noexcept;
    /// Height the top bar takes below the safe area's top, in pixels.
    [[nodiscard]] float barHeight() const noexcept;
    /// Height the bottom chrome takes from the grid, in pixels (iiSU dl3.j).
    [[nodiscard]] float bottomInset() const;
    /// Whether the clock bar's time and date stand either side of the dock: the screen is wide
    /// enough for them between it and the corner prompts.
    [[nodiscard]] bool clockBesideDock() const;

    void setStatus(std::string text) {
        status_ = std::move(text);
    }
    void setClock(std::string text) {
        clock_ = std::move(text);
    }
    /// The date the clock bar shows under the time.
    void setDate(std::string text) {
        date_ = std::move(text);
    }
    void setBattery(std::optional<device::BatteryStatus> battery) noexcept {
        battery_ = battery;
    }
    [[nodiscard]] const std::optional<device::BatteryStatus>& battery() const noexcept {
        return battery_;
    }
    void setLaunchers(std::vector<LauncherBadge> launchers) {
        launchers_ = std::move(launchers);
    }
    /// The dock's item widths (`itemWidths`), which the clock bar stands either side of.
    void setDockItems(std::vector<float> items) {
        dockItems_ = std::move(items);
    }
    /// The centre title pill's text; empty draws no pill.
    void setTitle(std::string title) {
        title_ = std::move(title);
    }
    /// The breadcrumb trail; an empty trail draws nothing.
    void setTrail(Trail trail) {
        trail_ = std::move(trail);
    }
    /// Each level of the trail where the top bar draws it.
    [[nodiscard]] std::vector<Rect> crumbCells() const;
    /// What each button does now; the corners name only the ones that do something.
    void setHints(const HintContext& hints) noexcept {
        hints_ = hints;
    }
    /// Keeps room under the grid for `prompts` in the start corner, at least `homeStartPrompts`;
    /// reports whether that changed `bottomInset`'s number of them.
    bool setStartPromptRoom(int prompts) noexcept;
    /// A launcher's badge where the top bar draws it, with the room a pointer takes it in.
    struct BadgeCell {
        LauncherBadge badge;
        Rect hit;
    };
    /// The badges the top bar shows, in order.
    [[nodiscard]] std::vector<BadgeCell> badgeCells() const;
    /// A touch button's circle, the row's height, and the finger-sized room around it.
    struct TouchButtonCell {
        Rect body;
        Rect hit;
    };
    /// Which touch buttons the top bar shows: Back before the trail, the menu before the status;
    /// `prompts` puts the corner prompts side by side, each a finger's height.
    struct TouchButtons {
        bool back{false};
        bool menu{false};
        bool prompts{false};
    };
    void setTouchButtons(TouchButtons buttons) noexcept {
        touchButtons_ = buttons;
    }
    /// Where the top bar draws `button`, or nothing while it is not shown.
    [[nodiscard]] std::optional<TouchButtonCell> touchButtonCell(TouchButton button) const;
    /// A corner prompt where it is drawn, and the room a pointer takes it in: its row, at least
    /// 48 dp wide.
    struct PromptCell {
        Prompt prompt;
        Rect hit;
    };
    [[nodiscard]] std::vector<PromptCell> promptCells() const;
    void setToast(std::string text, bool isError, Clock::time_point now);
    /// Clears a toast whose time is up.
    void tick(Clock::time_point now);

    [[nodiscard]] const std::string& status() const noexcept {
        return status_;
    }
    [[nodiscard]] const std::string& toast() const noexcept {
        return toast_;
    }
    /// The time as the top bar spells it.
    [[nodiscard]] const std::string& clock() const noexcept {
        return clock_;
    }
    [[nodiscard]] bool toastIsError() const noexcept {
        return toastError_;
    }

    /// What the pointer rests on in the top bar: a level of the trail, a launcher's badge.
    struct TopBarHover {
        std::optional<std::size_t> crumb;
        /// The visible badge the pointer is on, by its place in the row.
        std::optional<std::size_t> launcher;
        std::optional<TouchButton> button;
    };

    /// The ground, kept in a layer and drawn again when the theme or the size changes.
    void drawGround(Canvas& canvas);
    /// The theme's clock bar: a band along the bottom edge the dock stands on, the time before the
    /// dock and the date after it, or both on a line above it on a narrow screen; nothing for a
    /// theme without one.
    void drawClockBar(Canvas& canvas) const;
    /// The top bar, kept in a layer over its rows and drawn again when what it shows changes.
    void drawTopBar(Canvas& canvas, const TopBarHover& hover);
    /// The corner prompts, kept in a layer over their panels.
    void drawHints(Canvas& canvas);
    /// The toast, centred low on the screen and kept above `floor`, the top of what the shell
    /// draws along the bottom edge (the dock).
    void drawToast(Canvas& canvas, float floor) const;
    /// Adds what the ground, the clock bar, the corner prompts and the toast draw.
    void print(gpu2d::Fingerprint& out) const;
    /// Adds what the top bar draws, but for the pointer on it.
    void printTopBar(gpu2d::Fingerprint& print) const;
    /// Adds what the corner prompts draw and where.
    void printHints(gpu2d::Fingerprint& print) const;

  private:
    /// One hundredth of the window's shorter side, the unit of openSU's own chrome.
    [[nodiscard]] float unit() const noexcept;
    void paintGround(Canvas& canvas) const;
    void paintTopBar(Canvas& canvas, const TopBarHover& hover);
    /// What every chrome layer is drawn from: the window and the theme.
    void addFrame(gpu2d::Fingerprint& print) const;
    void printGround(gpu2d::Fingerprint& print) const;
    [[nodiscard]] TopBarMetrics metrics() const noexcept;
    [[nodiscard]] DockLayout dockLayout() const;
    /// The room the clock bar's time and date take above the prompt row, in pixels; none
    /// without the bar or beside the dock.
    [[nodiscard]] float clockRow() const;
    /// The clock the status pill shows: none when the theme moves it to the clock bar.
    [[nodiscard]] const std::string& pillClock() const noexcept;
    void drawTitlePill(Canvas& canvas, const TopBarLayout& bar) const;
    /// The title pill's body in the row and the width its text is fitted to.
    struct TitleCell {
        Rect body;
        float textWidth{};
    };
    /// None without a title, or when the row leaves it less than the pill's least width.
    [[nodiscard]] std::optional<TitleCell> titleCell(const TopBarLayout& bar) const;
    /// Where the trail may stand: from the row's start to the title pill or the status pill.
    [[nodiscard]] BreadcrumbFrame crumbFrame() const;
    /// Where the trail may stand before the title pill takes its share.
    [[nodiscard]] BreadcrumbFrame trailRoom(const TopBarLayout& bar) const;
    /// One corner prompt panel of (glyph, label) entries (iiSU jj2.b): its glass body, the glyph
    /// column's width and each entry's row.
    struct PromptPanel {
        Rect body;
        float column{};
        std::vector<std::pair<Prompt, Rect>> rows;
    };
    [[nodiscard]] std::optional<PromptPanel> promptPanel(const std::vector<Prompt>& prompts,
                                                         bool atEnd) const;
    void drawPromptPanel(Canvas& canvas, const std::vector<Prompt>& prompts, bool atEnd) const;
    [[nodiscard]] TopBarLayout topBarLayout() const;

    Clock::time_point now_{};
    Clock::time_point toastUntil_{};
    gpu2d::ui::Typesetter& text_;
    IconAtlas& icons_;
    BreadcrumbPainter crumbs_;
    ButtonGlyphPainter glyphs_;
    std::string status_;
    std::string clock_;
    std::string date_;
    /// Stands for the pill's clock while the theme leaves it out.
    std::string noClock_;
    std::vector<LauncherBadge> launchers_;
    std::string title_;
    Trail trail_;
    std::string toast_;
    StatusPillPainter statusPill_;
    int width_{};
    int height_{};
    float dp_{1.0f};
    gpu2d::ui::Insets safe_;
    float displayDp_{1.0f};
    std::optional<device::BatteryStatus> battery_;
    bool toastError_{false};
    GlassPainter glass_;
    TouchButtonPainter touchButtonPainter_;
    TouchButtons touchButtons_;
    HintContext hints_;
    int startPromptRoom_{homeStartPrompts};
    theme::InterfaceTheme tokens_;
    /// Counts the themes set, so a layer knows the theme changed without comparing it.
    std::uint64_t themeRevision_{};
    gpu2d::Layer ground_;
    std::optional<std::uint64_t> groundPrint_;
    gpu2d::Layer topBar_;
    std::optional<std::uint64_t> topBarPrint_;
    gpu2d::Layer hintsLayer_;
    std::optional<std::uint64_t> hintsPrint_;
    std::vector<float> dockItems_{plainItem, wideItem};
};

} // namespace opensu::ui
