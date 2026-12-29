// game_page_facts — what the page of a game beside the list says that its tile does not hold: the
// other versions of it, how large it is and what saves it has, and what is in a folder.
// `app::GamePage` finds them out for the page a home style asks for. Pure.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "library/game.hpp"
#include "library/shelf.hpp"

namespace opensu::ui {

/// The game or folder a page is about, and which showing of the shelf asked.
struct PageAsk {
    /// Empty for a page of no game.
    std::string gameId{};
    std::optional<library::Folder> folder{};
    std::uint64_t shelf{0};

    bool operator==(const PageAsk&) const = default;
};

/// Another version of the page's game.
struct PageVersion {
    /// Its `library::buildKey`.
    std::string gameId{};
    std::string name{};
    std::string note{};
    /// Whether `note` says it is there to play.
    bool installed{false};

    bool operator==(const PageVersion&) const = default;
};
[[nodiscard]] PageVersion pageVersionOf(const library::Game& version, const library::Game& shown,
                                        const std::string& name);

/// A game in the page's folder.
struct PageCover {
    std::string gameId{};
    std::string title{};
    std::filesystem::path art{};

    bool operator==(const PageCover&) const = default;
};

struct GamePageFacts {
    std::string gameId{};
    std::optional<library::Folder> folder{};
    /// The folder's games, in the order it lists them.
    std::vector<PageCover> inside{};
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
