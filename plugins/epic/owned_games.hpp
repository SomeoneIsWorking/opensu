// owned_games — the games the signed-in account owns that this system can run, with what Epic's
// catalogue says of each. The catalogue is asked per game, so its answers are kept, and asked for
// again when a game's build changes.
#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "hosts.hpp"
#include "session.hpp"
#include "web_client.hpp"

namespace opensu::epic {

/// A build the account owns.
struct Asset {
    /// Epic's name for the game, and openSU's id of it.
    std::string app;
    std::string build;
    /// What it is called by in the catalogue.
    std::string space{};
    std::string item;
    /// The system it is for: "Windows" or "Mac".
    std::string system{};
};

/// Where a game keeps the saves Epic's cloud takes, as the catalogue says it.
struct SaveRules {
    /// "{AppData}/Studio/Game"; empty when the cloud takes none.
    std::string folder;
    /// Patterns of the files that are saves, any without one, and of those that are not.
    std::vector<std::string> only;
    std::vector<std::string> never;
};

/// What the catalogue says of a game.
struct CatalogEntry {
    std::string title;
    std::string developer;
    std::string cover;
    std::string wide;
    std::string logo;
    /// A game of its own: no add-on, tool or engine content.
    bool game{false};
    /// The catalogue's name of the game it is an add-on of; empty for none.
    std::string addOnOf{};
    /// Another store's launcher installs and starts it.
    std::string runBy;
    SaveRules saves{};
};

struct OwnedGame {
    Asset asset;
    CatalogEntry entry;
    /// The add-ons the account owns that have files of their own.
    std::vector<Asset> addOns{};
};

/// Epic's answers read. Each throws std::runtime_error for one of another shape.
[[nodiscard]] std::vector<Asset> readAssets(std::string_view answer);
[[nodiscard]] CatalogEntry readEntry(std::string_view answer, const std::string& item);

class OwnedGames {
  public:
    /// How many of the catalogue's answers are in.
    using Progress = std::function<void(std::size_t done, std::size_t total)>;

    OwnedGames(const Hosts& hosts, const net::WebClient& web, const Session& session,
               std::filesystem::path catalogFile)
        : hosts_{hosts}, web_{web}, session_{session}, file_{std::move(catalogFile)} {
    }

    /// Asks Epic for them; `progress` is called on this thread. Throws SignedOut, Stopped or
    /// std::runtime_error.
    [[nodiscard]] std::vector<OwnedGame> ask(const std::stop_token& stop,
                                             const Progress& progress) const;

    /// What the catalogue said of `app` when it was last asked; empty when it never was.
    [[nodiscard]] CatalogEntry known(const std::string& app) const;

  private:
    [[nodiscard]] std::string get(const std::stop_token& stop, const std::string& url,
                                  const std::string& signIn) const;

    const Hosts& hosts_;
    const net::WebClient& web_;
    const Session& session_;
    std::filesystem::path file_;
};

} // namespace opensu::epic
