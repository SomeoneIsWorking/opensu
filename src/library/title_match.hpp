// title_match — whether a name another site gives a game is that of the game a title names. Sites
// answer a search with their nearest names, which are often other games.
#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace opensu::library {

/// The place in `names` of the one that is the game `title` names, nothing when none is. Case,
/// accents, punctuation, dump tags, "the", a leading maker's name (`withoutMaker`) and II for 2 do
/// not count. The same name goes first, then one that differs in
/// - the words of an edition or a port at the end ("HD", "Gold Edition", "Revamped");
/// - the number before a subtitle both have ("Crash Bandicoot - Warped");
/// - a subtitle one of them lacks after a numbered title ("Tomba! 2");
/// - the series ahead of the subtitle `title` is ("Wind Waker HD").
/// Among equals the first of `names` wins.
[[nodiscard]] std::optional<std::size_t> matchingTitle(std::string_view title,
                                                       std::span<const std::string> names);

/// `title` without the publisher some dumps are filed under ("Disney-Pixar Toy Story 2", "Disney's
/// Hercules").
[[nodiscard]] std::string_view withoutMaker(std::string_view title);

} // namespace opensu::library
