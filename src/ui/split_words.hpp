// split_words — what Split says and offers on the focused game's page and beside its list: the
// buttons, the line under the title, the boxes, and the letter over each run of names. Pure.
#pragma once

#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

#include "game_page_facts.hpp"
#include "showcase_words.hpp"
#include "tile.hpp"

namespace opensu::ui {

/// The focused tile's buttons; none without a tile.
[[nodiscard]] std::vector<ShowcaseControl> splitButtons(const Tile* tile,
                                                        const GamePageFacts& facts);

/// The line under the title: who made the game, when, where it is from and what stands in its
/// way; a folder's count.
[[nodiscard]] std::vector<ShowcaseFact> splitFacts(const Tile& tile);

/// One box: what it is, and its value, empty while that is found out.
struct PageStat {
    std::string label;
    std::string value;
};
[[nodiscard]] std::vector<PageStat> splitStats(const Tile& tile, const GamePageFacts& facts,
                                               std::chrono::system_clock::time_point now);

/// The letter each tile stands under in a list by name: its title's first, "#" for one that starts
/// with none; empty for a tile that is no game.
[[nodiscard]] std::vector<std::string> splitLetters(const std::vector<Tile>& tiles);
/// The tile a jump of one letter `by` (1 on, -1 back) lands on from `from`: the next letter's
/// first, or this letter's first and then the one's before.
[[nodiscard]] std::size_t letterJump(const std::vector<std::string>& letters, std::size_t from,
                                     int by);

} // namespace opensu::ui
