// text_fold — the form titles are compared in when the player searches: lower case, accents
// removed, runs of white space one space.
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace opensu::library {

/// `text` (UTF-8) with Latin letters folded to unaccented lower case ("Pokémon" -> "pokemon",
/// "Æon" -> "aeon"), combining marks dropped, the right single quote read as an apostrophe, runs
/// of white space made one space and the ends trimmed. Other characters are kept as they are.
[[nodiscard]] std::string foldText(std::string_view text);

/// How well folded `text` matches folded `needle`: 0 when it starts with it, 1 when a word does, 2
/// when it holds it anywhere, 3 when it holds each of its words, in any order; nothing otherwise.
[[nodiscard]] std::optional<int> matchRank(std::string_view text, std::string_view needle);

} // namespace opensu::library
