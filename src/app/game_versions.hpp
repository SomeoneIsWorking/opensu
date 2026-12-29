// game_versions — what a game's page says of its versions, kept in the settings and applied to the
// library at once: the game's default (`library::VersionDefaults`), and which game a port the
// player added is (`library::PortPicks`).
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "library/game.hpp"
#include "preferences.hpp"

namespace opensu::app {

class GameVersions {
  public:
    /// `games` is the library; `changed` marks it again and shows it.
    GameVersions(Preferences& preferences, const std::vector<library::Game>& games,
                 std::function<void()> changed)
        : preferences_{preferences}, games_{games}, changed_{std::move(changed)} {
    }

    /// Of a game with two builds, its build too.
    void makeDefault(const library::Game& version);
    /// `port` is a port of the game `title`; empty for a game of its own.
    void joinGame(const library::Game& port, const std::string& title);

  private:
    Preferences& preferences_;
    const std::vector<library::Game>& games_;
    std::function<void()> changed_;
};

} // namespace opensu::app
