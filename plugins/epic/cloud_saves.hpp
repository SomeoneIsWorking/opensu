// cloud_saves — a game's saves in Epic's cloud: what it holds of the player's, and those taken from
// it and given to it. openSU decides when, and backs up what a taking replaces. Nothing in the
// cloud is deleted. The addresses are those egs-api-rs documents
// (https://github.com/AchetaGames/egs-api-rs, MIT).
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "hosts.hpp"
#include "owned_games.hpp"
#include "session.hpp"
#include "user_folders.hpp"
#include "web_client.hpp"

namespace opensu::epic {

/// A game's saves here.
struct SavePlace {
    /// Epic's name for the game.
    std::string app;
    std::filesystem::path folder;
    SaveRules rules;
};

/// The folder `rules` name, for a game in `game` that Windows would run as the user with the
/// folders `user`. Throws std::runtime_error when it is outside of both.
[[nodiscard]] std::filesystem::path saveFolder(const SaveRules& rules,
                                               const std::filesystem::path& game,
                                               const UserFolders& user, const std::string& account);

/// Whether the file at `path` in the save folder is one of the saves.
[[nodiscard]] bool isSave(const SaveRules& rules, std::string_view path);

class CloudSaves {
  public:
    CloudSaves(const Hosts& hosts, const net::WebClient& web, const Session& session)
        : hosts_{hosts}, web_{web}, session_{session} {
    }

    /// A set of saves in the cloud, by its name; empty for none.
    struct Set {
        std::string name;
    };
    /// When the set called `name` was made, in Unix time; 0 when the name says none.
    [[nodiscard]] static std::int64_t madeAt(std::string_view name);

    /// How many parts of the saves are through.
    using Progress = std::function<void(std::size_t done, std::size_t total)>;

    // Each throws SignedOut, Stopped or std::runtime_error.
    /// The newest set.
    [[nodiscard]] Set newest(const std::stop_token& stop, const std::string& app) const;
    /// Makes the saves here those of the set `name`: all of them are fetched and checked first.
    void take(const std::stop_token& stop, const SavePlace& place, const std::string& name,
              const Progress& progress) const;
    /// Puts the saves here in the cloud as a set of their own, whose newest has to be `seen` still.
    [[nodiscard]] Set give(const std::stop_token& stop, const SavePlace& place,
                           const std::string& seen, const Progress& progress) const;

  private:
    struct File {
        std::string read;
        std::string write;
        std::string changed;
    };
    /// The newest set among `files`.
    [[nodiscard]] static Set newestOf(const std::map<std::string, File>& files);
    /// The game's files in the cloud, by path; with `wanted`, those, to be written.
    [[nodiscard]] std::map<std::string, File>
    files(const std::stop_token& stop, const std::string& app,
          const std::vector<std::string>& wanted = {}) const;
    [[nodiscard]] std::string fetch(const std::stop_token& stop, const File& file) const;

    const Hosts& hosts_;
    const net::WebClient& web_;
    const Session& session_;
};

} // namespace opensu::epic
