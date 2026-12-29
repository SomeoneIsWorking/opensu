// legendary — the games legendary installed on this machine, which the plugin takes over where they
// are, and the sign-in it keeps, there or in a program that runs it, for the player to go on with.
// Only read: legendary's own files stay as it left them.
#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>

#include "installs.hpp"
#include "session.hpp"

namespace opensu::epic {

class LegendaryGames {
  public:
    /// `config` is legendary's folder; one that is not there has no games.
    explicit LegendaryGames(std::filesystem::path config) : config_{std::move(config)} {
    }

    /// The sign-in legendary keeps; nothing when there is none, or it ran out.
    [[nodiscard]] std::optional<Session::Other> signIn() const;

    /// Notes in `installs` each game that is on the disk and not noted yet, with its add-ons and
    /// the lists of their files where legendary kept them.
    void handOver(const Installs& installs) const;

  private:
    struct Game;
    [[nodiscard]] std::map<std::string, Game> all() const;
    /// The build's list of files; empty when legendary has none of it.
    [[nodiscard]] std::optional<std::string> manifestOf(const std::string& app,
                                                        const Game& game) const;
    void noteFiles(const std::string& app, const Game& game, const Installs& installs) const;

    std::filesystem::path config_;
};

} // namespace opensu::epic
