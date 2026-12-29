// game_start — the command that starts an installed game as Epic's launcher does: with the
// arguments its build names, and a code that signs the game in when Epic gave one. The arguments
// are those the Epic Online Services documentation has a launcher pass.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "installs.hpp"
#include "session.hpp"

namespace opensu::epic {

/// The words of a command line, `"` around one with spaces.
[[nodiscard]] std::vector<std::string> wordsOf(std::string_view line);

/// What `app` gets on its command line. Without a `code` it starts signed out, as it does offline.
[[nodiscard]] std::vector<std::string> argumentsOf(const std::string& app, const Installed& game,
                                                   const Session::Player& player,
                                                   const std::optional<std::string>& code);

} // namespace opensu::epic
