// uninstall_job — one store game uninstalled, off the main loop, as an `InstallJob` so it shares
// the install's thread, reports, state and one-at-a-time rule. Steam removes its app through its
// own uninstaller and the job waits for the manifest to go; a Steam game fumarole installed runs
// `fumarole uninstall <appid>`; Epic runs `legendary uninstall <app>
// -y`; GOG deletes the recorded folder only when it lies inside the root openSU gave gogdl,
// then forgets the record. No Wine prefix and no ROM is ever deleted.
#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "install_job.hpp"
#include "library/game.hpp"
#include "library/game_builds.hpp"
#include "library/gog_installs.hpp"
#include "steam/client.hpp"

namespace opensu::app {

/// What uninstalling a game removes, in words for the confirm, or why it cannot be uninstalled.
struct Removal {
    /// Why not; empty when it can be.
    std::string refusal{};
    /// "Steam uninstalls the Steam copy", "deletes the GOG copy at <folder>", ...
    std::string what{};
};

class UninstallJob final : public InstallJob {
  public:
    /// Epic games go through `legendary`, fumarole's through `fumarole`; GOG's records and games
    /// are under `dataDir`.
    UninstallJob(steam::Client& steam, std::string legendary, std::string fumarole,
                 const std::filesystem::path& dataDir);
    ~UninstallJob();

    /// The next start()'s game: its store, whether fumarole installed it, and the folder that
    /// store installs under (GOG's root is inside it; none is openSU's data directory). Of a game
    /// with two builds only the one `game` stands for goes. Call while idle.
    void setGame(const library::Game& game, std::optional<std::filesystem::path> folder) {
        store_ = game.source;
        fromFumarole_ = game.fromFumarole;
        folder_ = std::move(folder);
        build_ = library::hasTwoBuilds(game) ? std::optional{library::buildOf(game)} : std::nullopt;
    }

    /// What uninstalling `game` would remove, with its store's install `folder` as setStore takes
    /// it; or why it cannot.
    [[nodiscard]] Removal removal(const library::Game& game,
                                  const std::optional<std::filesystem::path>& folder) const;

  private:
    void run(const std::stop_token& stop, const std::string& appId) override;
    void uninstallSteam(const std::stop_token& stop, const std::string& appId);
    void uninstallFumarole(const std::stop_token& stop, const std::string& appId);
    void uninstallEpic(const std::stop_token& stop, const std::string& appName);
    void uninstallGog(const std::string& gameId);
    /// The folder of `record` that openSU made and may delete, of game `id` under `folder`; nothing
    /// for one it only knows.
    [[nodiscard]] std::optional<std::filesystem::path>
    owned(const library::gog::Installed& record, const std::string& id,
          const std::optional<std::filesystem::path>& folder) const;

    steam::Client& steam_;
    std::string legendary_;
    std::string fumarole_;
    library::gog::Paths paths_;
    library::gog::InstallRecords records_;
    /// The store and install folder of the job being started. Set while idle.
    library::Source store_{library::Source::Steam};
    bool fromFumarole_{false};
    std::optional<std::filesystem::path> folder_;
    /// The one build to remove of a game with two.
    std::optional<library::StoreBuild> build_;
};

} // namespace opensu::app
