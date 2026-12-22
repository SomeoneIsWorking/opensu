// showcase_words — what Showcase says and offers round its rows: the sections along the top, the
// line about the focused tile and its buttons. Pure.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "home_style.hpp"
#include "icon_catalogue.hpp"
#include "tile.hpp"

namespace opensu::ui {

/// Something to press: a section, a button.
struct ShowcaseControl {
    HomeStyle::Press press;
    std::string label;
    std::optional<Icon> icon{};
    /// Drawn as three lines, for a menu.
    bool lines{false};
    /// What A on the tile itself does.
    bool primary{false};
};

/// The sections, Settings, and with a finger Back, Search and the Guide menu.
[[nodiscard]] std::vector<ShowcaseControl> showcaseSections(const std::vector<DockTab>& tabs,
                                                            const HomeStyle::Touch& touch);
/// The focused tile's buttons; none without a tile.
[[nodiscard]] std::vector<ShowcaseControl> showcaseButtons(const Tile* tile);

/// One thing said about the focused tile.
struct ShowcaseFact {
    enum class Tone : std::uint8_t { Plain, Favourite, Notice };
    std::string text;
    Tone tone{Tone::Plain};
};
/// How long a game was played: "31 hours", "12 min".
[[nodiscard]] std::string playTimeText(int minutes);
/// When it was played and how long, where it is from, and what stands in its way.
[[nodiscard]] std::vector<ShowcaseFact> showcaseFacts(const Tile& tile,
                                                      std::chrono::system_clock::time_point now);

} // namespace opensu::ui
