// launcher_badges — the launchers opensu depends on, as icons inline in the top bar's status
// pill where iiSU has its bell: each launcher's logo with a presence dot for its state, then the
// Downloads badge while anything downloads or an update waits, ringed with the downloads' progress
// and counting both in a bubble, and the Now playing badge
// while a game runs here or on a paired openSU. The status pill painter draws them with the
// clock.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "gpu2d/ui/typesetter.hpp"
#include "paint.hpp"

#include "glass.hpp"
#include "home_layout.hpp"
#include "library/game.hpp"
#include "vector_icon.hpp"

namespace opensu::ui {

/// How a launcher is doing, as its badge shows it.
enum class ServiceState : std::uint8_t {
    /// Not on this machine or not in use; no badge.
    Hidden,
    Starting,
    Ready,
    /// Unusable until the player acts, such as signing in, or broken.
    Failed,
    /// Something outside opensu holds it.
    Blocked,
};

/// The page a badge with no store opens.
enum class BadgePage : std::uint8_t { Downloads, NowPlaying };

struct LauncherBadge {
    Icon icon{Icon::Steam};
    /// The store it stands for, which a click opens; none for a page's badge, which opens `page`.
    std::optional<library::Source> source{library::Source::Steam};
    BadgePage page{BadgePage::Downloads};
    ServiceState state{ServiceState::Hidden};
    /// How far what it downloads is, 0 to 1.
    std::optional<double> progress;
    /// What its bubble counts (the downloads under way and the updates waiting); none at 0.
    std::size_t count{};

    bool operator==(const LauncherBadge&) const = default;
};

/// Where the badges go, in pixels.
struct BadgeRow {
    /// One circle's bounds per visible badge, in order (`TopBarLayout::launchers`).
    std::span<const Rect> cells;
    /// The visible badge the pointer is on, by its place in the row.
    std::optional<std::size_t> hovered;
    /// Drives the starting spinner.
    double seconds{};
};

class LauncherBadgePainter {
  public:
    LauncherBadgePainter(gpu2d::ui::Typesetter& text, IconAtlas& icons) noexcept
        : text_{text}, icons_{icons} {
    }

    /// Draws the visible badges, each in its cell of `row`, in the ink of the glass they stand on.
    void paint(Canvas& canvas, std::span<const LauncherBadge> badges, const BadgeRow& row,
               const GlassLook& look);

  private:
    void paintOne(Canvas& canvas, const LauncherBadge& badge, const BadgeRow& row,
                  const GlassLook& look, std::size_t cell);

    gpu2d::ui::Typesetter& text_;
    IconAtlas& icons_;
};

} // namespace opensu::ui
