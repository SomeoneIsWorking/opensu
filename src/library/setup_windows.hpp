// setup_windows — the setup windows of known games (`assets/setup-windows.json`): the ones a game
// shows before its own and that are made for a mouse. A game is listed by its store ids with each
// such window's title, or the program that shows it. One whose ids are not known is listed by
// title alone, which then counts in any game.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game.hpp"

namespace opensu::library {

class SetupWindows {
  public:
    /// Nothing listed.
    SetupWindows() = default;

    /// The list in `text`; nothing with `error` when it is malformed.
    [[nodiscard]] static std::optional<SetupWindows> parse(std::string_view text,
                                                           std::string& error);
    /// The list shipped in `assetsDir`; none, said in the log, when it cannot be read.
    [[nodiscard]] static SetupWindows shipped(const std::filesystem::path& assetsDir);

    /// Whether a window titled `title`, shown by a program with the file name `program`, is a
    /// setup window of `game`.
    [[nodiscard]] bool has(const Game& game, std::string_view title,
                           std::string_view program) const;

  private:
    /// A window by its title or its program, whichever is given; both when both are.
    struct Window {
        std::string title;
        std::string program;
    };
    struct Listed {
        /// The game's id in each store it is known by.
        std::vector<std::pair<Source, std::string>> ids;
        std::vector<Window> windows;
    };

    std::vector<Listed> games_;
};

} // namespace opensu::library
