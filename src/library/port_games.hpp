// port_games — which game a fan port is, so the two are one entry (`gameTitles`): what the player
// said, else what the port declares in its `.desktop` entry or bundle (`PortDeclaration`), else
// openSU's list of known ports (`assets/ports.json`). A port that holds several games is a version
// of each.
#pragma once

#include <cstddef>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "game.hpp"

namespace opensu::library {

/// The shipped list of ports.
class KnownPorts {
  public:
    struct Port {
        std::string name;
        /// What its Play shows; its name where the list gives no shorter one.
        std::string label;
        /// What starts the port in each of `games`, in their order; empty when nothing does.
        std::vector<std::vector<std::string>> args;
        /// The games it holds, by title.
        std::vector<std::string> games;
        /// It starts a game from its disc image as the only argument.
        bool takesDisc{false};
    };

    KnownPorts() = default;
    /// The list in `assetsDir`; an empty one, with a warning, when it cannot be read.
    [[nodiscard]] static KnownPorts shipped(const std::filesystem::path& assetsDir);

    /// The port called `title`, alone or beside its one game ("COGBox (Gears of War)", "Luigi's
    /// Mansion 3 (Hotel Luigi)"); null for none.
    [[nodiscard]] const Port* find(std::string_view title) const;
    /// Every name of the game `title`, the usual one first; `title` alone for a game of one name.
    [[nodiscard]] std::vector<std::string> spellings(const std::string& title) const;

  private:
    std::vector<std::vector<std::string>> spellings_;
    std::vector<Port> ports_;
    /// Places in the two, by `titleKey`.
    std::unordered_map<std::string, std::size_t> spellingOf_;
    std::unordered_map<std::string, std::size_t> portOf_;
};

/// Which game the player said a game they added is, by its id; kept in `settings.json`.
class PortPicks {
  public:
    using Titles = std::map<std::string, std::string, std::less<>>;

    PortPicks() = default;
    explicit PortPicks(Titles titles) : titles_{std::move(titles)} {
    }

    /// `id` is a port of the game `title`; an empty one says it is no port, whatever the list says.
    void set(const std::string& id, std::string title);
    /// Null while the player said nothing.
    [[nodiscard]] const std::string* of(const std::string& id) const;
    [[nodiscard]] const Titles& titles() const noexcept {
        return titles_;
    }

    bool operator==(const PortPicks&) const = default;

  private:
    Titles titles_;
};

/// The game of the box art `<system>/<title>`, without its dump tags; empty when it is not written
/// so.
[[nodiscard]] std::string boxArtTitle(std::string_view boxArt);

/// Each of `games` that is a port holding several games as one version per game, the first under
/// its own id; one that declares them starts the game with `--title <slug>`.
[[nodiscard]] std::vector<Game> splitPorts(std::vector<Game> games, const KnownPorts& known);

/// Sets `versionOf` of the games the player added, here or on another openSU, that are ports,
/// `portName` and `portTitled` of every port, and the disc one starts its game from.
void applyPorts(std::vector<Game>& games, const KnownPorts& known, const PortPicks& picks);

/// The games `port` could be a port of, by title: those sharing the most words with it first, then
/// the rest from A to Z. One title for each game, and none for `port` itself.
[[nodiscard]] std::vector<std::string> portCandidates(const std::vector<Game>& games,
                                                      const Game& port);

} // namespace opensu::library
