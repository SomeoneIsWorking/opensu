// game_page_facts — what the page of a game beside the list says that its tile does not hold: the
// other versions of it, how large it is and what saves it has. `app::GamePage` finds them out for
// the page a home style asks for. Pure.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "library/game.hpp"

namespace opensu::ui {

/// The game a page is about, and which showing of the shelf asked.
struct PageAsk {
    /// Empty for a page of no game.
    std::string gameId{};
    std::uint64_t shelf{0};

    bool operator==(const PageAsk&) const = default;
};

/// Another version of the page's game.
struct PageVersion {
    std::string gameId{};
    std::string name{};
    std::string note{};
    /// Whether `note` says it is there to play.
    bool installed{false};

    bool operator==(const PageVersion&) const = default;
};
[[nodiscard]] PageVersion pageVersionOf(const library::Game& version, const library::Game& shown);

struct GamePageFacts {
    std::string gameId{};
    std::vector<PageVersion> versions{};
    bool favourite{false};
    /// Whether it has settings of its own to open.
    bool settings{false};
    /// Nothing where there is none to tell; empty while it is being found out.
    std::optional<std::string> size{};
    std::optional<std::string> saves{};

    bool operator==(const GamePageFacts&) const = default;
};

} // namespace opensu::ui
