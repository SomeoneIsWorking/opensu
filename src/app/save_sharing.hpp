// save_sharing — the shell's shared saves on its loop: the folder or WebDAV share Settings › System
// › Profiles and saves names (`share`) and the LAN's paired openSUs while LAN is on (their group
// set by `lan::LanNode`), both through `save_sync::SaveSync`; an Epic or GOG game's saves, and
// those of a plugin whose store has a cloud, through that cloud (`save_sync::StoreCloud`) instead.
// The saves it syncs are the active profile's. A launch is held while a game's saves are taken
// first
// (`before`), the game running is not replaced, and how a game's saves stand is for its details
// page.
#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "library/emulator_catalog.hpp"
#include "library/game.hpp"
#include "library/gog_auth.hpp"
#include "net/web_client.hpp"
#include "observe/observable.hpp"
#include "plugin/program/programs.hpp"
#include "plugin_cloud.hpp"
#include "profiles/profile_book.hpp"
#include "save_sync/save_sync.hpp"
#include "save_sync/store_cloud.hpp"
#include "secrets/secret_store.hpp"
#include "settings/settings.hpp"

namespace opensu::app {

/// The secrets a share is opened with.
inline constexpr std::string_view sharePassphraseSecret = "save-share-passphrase";
inline constexpr std::string_view webDavPasswordSecret = "save-share-webdav-password";

class SaveSharing {
  public:
    /// The stores' clouds.
    struct Clouds {
        /// Holds what each last synced.
        std::filesystem::path stateDir;
        /// Holds GOG's sign-in.
        std::filesystem::path dataDir;
        library::gog::Endpoints gog{};
        /// The Wine prefix a game runs in. Main loop only.
        std::function<std::filesystem::path(const library::Game&)> winePrefix;
    };

    SaveSharing(save_sync::SaveSync::Setup setup, Clouds clouds, secrets::SecretStore secrets,
                const profiles::ProfileBook& profiles);

    /// The engine the LAN adds its paired openSUs to.
    [[nodiscard]] save_sync::SaveSync& engine() noexcept {
        return *sync_;
    }

    /// The games of the plugins that are on and have a cloud sync with it from now on.
    void usePlugins(const plugin::program::Programs& programs);
    /// Shares saves with the folder or WebDAV share `settings` names from now on, or none.
    void share(const settings::Settings& settings);
    /// The installed games and the catalog their saves are found through.
    void know(const std::vector<library::Game>& games,
              const library::roms::EmulatorCatalog& catalog);

    /// Holds `game`'s launch as `profile` while that profile's saves are synced, then calls
    /// `launch`; false, and nothing held, when no target can be asked now or a launch is held
    /// already.
    [[nodiscard]] bool before(const library::Game& game, const std::string& profile,
                              std::function<void()> launch);
    [[nodiscard]] bool holding() const noexcept {
        return held_.has_value();
    }
    /// The games the shell runs now, by id. Every frame, main loop only.
    void playing(std::vector<std::string> gameIds);
    /// The game, played as `profile`, ended: that profile's saves go to the targets.
    void ended(const library::Game& game, const std::string& profile);
    void look(const library::Game& game);
    void syncNow(const library::Game& game);
    void keep(const library::Game& game, const std::string& targetId, bool theirs);
    [[nodiscard]] std::vector<save_sync::TargetSaves> standings(const std::string& gameId) const;
    [[nodiscard]] bool syncing(const std::string& gameId) const;
    /// Counts the times how some game's saves stand changed, as of the last `service`, to watch;
    /// `standings` has one game's.
    [[nodiscard]] const observe::Observable<std::uint64_t>& changes() const noexcept {
        return changes_;
    }

    /// Lets a held launch go once its saves are synced and passes on the sync's news. Every
    /// frame, main loop only.
    void service();

  private:
    struct Playing {
        std::mutex mutex;
        std::vector<std::string> gameIds;
    };
    struct Held {
        std::uint64_t ticket{0};
        /// Whose ticket: a store's cloud's, else (null) the shared saves'.
        const save_sync::StoreCloud* cloud{nullptr};
        std::function<void()> launch;
    };

    /// Adds the cloud `store`, whose record is `record` in the state folder.
    void addCloud(std::unique_ptr<save_sync::CloudStore> store, std::string_view record);
    /// The cloud `game`'s saves go to, or null.
    [[nodiscard]] save_sync::StoreCloud* cloudOf(const library::Game& game) const;
    /// `game` with the Wine prefix it runs in.
    [[nodiscard]] library::Game placed(library::Game game) const;

    net::WebClient web_;
    secrets::SecretStore secrets_;
    const profiles::ProfileBook& profiles_;
    std::function<std::filesystem::path(const library::Game&)> winePrefix_;
    std::filesystem::path stateDir_;
    observe::Observable<std::uint64_t> changes_;
    std::shared_ptr<Playing> playing_{std::make_shared<Playing>()};
    std::shared_ptr<std::atomic<bool>> news_{std::make_shared<std::atomic<bool>>(false)};
    std::optional<Held> held_;
    /// Last, so they stop before what their callbacks reach goes.
    std::vector<std::unique_ptr<save_sync::StoreCloud>> clouds_;
    /// Those of `clouds_` that are plugins', which stay while their plugin is off.
    std::vector<PluginCloud*> pluginClouds_;
    std::unique_ptr<save_sync::SaveSync> sync_;
};

} // namespace opensu::app
