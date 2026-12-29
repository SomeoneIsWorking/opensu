#include "save_sharing.hpp"

#include <algorithm>
#include <utility>

#include "launch/emulator_running.hpp"
#include "lucent/log.h"
#include "save_sync/epic_cloud.hpp"
#include "save_sync/folder_share.hpp"
#include "save_sync/gog_cloud_store.hpp"
#include "save_sync/share_target.hpp"
#include "save_sync/webdav_share.hpp"

namespace opensu::app {
namespace {

constexpr std::string_view shareGroup = "share";

std::string secretOf(const secrets::SecretStore& secrets, std::string_view name) {
    std::string error;
    std::optional<secrets::SecretStore::Found> found = secrets.read(name, error);
    if (!error.empty()) {
        lucent::warn("saves", "the secret {} cannot be read: {}", name, error);
    }
    return found ? std::move(found->value) : std::string{};
}

/// "nas.local" for "https://nas.local:8443/dav/".
std::string hostOf(const std::string& url) {
    std::string origin = net::originOf(url);
    if (const std::size_t scheme = origin.find("://"); scheme != std::string::npos) {
        origin.erase(0, scheme + 3);
    }
    origin = origin.substr(0, origin.find('/'));
    if (const std::size_t port = origin.rfind(':');
        port != std::string::npos && origin.find(']', port) == std::string::npos) {
        origin.erase(port);
    }
    return origin.empty() ? std::string{"WebDAV"} : origin;
}

} // namespace

SaveSharing::SaveSharing(save_sync::SaveSync::Setup setup, Clouds clouds,
                         secrets::SecretStore secrets, const profiles::ProfileBook& profiles)
    : secrets_{std::move(secrets)}, profiles_{profiles}, winePrefix_{std::move(clouds.winePrefix)},
      stateDir_{std::move(clouds.stateDir)} {
    setup.changed = [news = news_] {
        news->store(true);
    };
    addCloud(std::make_unique<save_sync::EpicCloud>(), save_sync::epicSavesFile);
    addCloud(std::make_unique<save_sync::GogCloudStore>(clouds.dataDir, std::move(clouds.gog)),
             save_sync::gogSavesFile);
    setup.inUse = [playing = playing_](const library::Game& game,
                                       const library::saves::EmulatorSaves& kept) {
        {
            const std::lock_guard lock{playing->mutex};
            if (std::ranges::find(playing->gameIds, game.id) != playing->gameIds.end()) {
                return "Close " + game.title + " first: it is running";
            }
        }
        return launch::runningRefusal(kept);
    };
    setup.seatOf = [&profiles](const std::string& profile) {
        return profiles.seatOf(profile);
    };
    sync_ = std::make_unique<save_sync::SaveSync>(std::move(setup));
}

void SaveSharing::addCloud(std::unique_ptr<save_sync::CloudStore> store, std::string_view record) {
    clouds_.push_back(std::make_unique<save_sync::StoreCloud>(
        save_sync::StoreCloud::Setup{.store = std::move(store),
                                     .recordFile = stateDir_ / record,
                                     .backups = stateDir_,
                                     .changed = [news = news_] {
                                         news->store(true);
                                     }}));
}

void SaveSharing::usePlugins(const plugin::program::Programs& programs) {
    for (const library::Source source : programs.sources()) {
        const std::shared_ptr<const plugin::program::Client> client = programs.clientOf(source);
        if (client->can("cloud_saves") &&
            std::ranges::find(pluginClouds_, source, &PluginCloud::source) == pluginClouds_.end()) {
            auto store = std::make_unique<PluginCloud>(source);
            pluginClouds_.push_back(store.get());
            addCloud(std::move(store), library::key(source) + "-saves.json");
        }
    }
    for (PluginCloud* const cloud : pluginClouds_) {
        std::shared_ptr<const plugin::program::Client> client = programs.clientOf(cloud->source());
        cloud->use(client != nullptr && client->can("cloud_saves") ? std::move(client) : nullptr);
    }
}

void SaveSharing::share(const settings::Settings& settings) {
    std::unique_ptr<save_sync::SaveShare> share;
    std::string name;
    switch (settings.saveShare) {
    case settings::SaveShareKind::Off:
        break;
    case settings::SaveShareKind::Folder:
        if (!settings.saveShareFolder.empty()) {
            share = std::make_unique<save_sync::FolderShare>(settings.saveShareFolder);
            const std::filesystem::path& folder = settings.saveShareFolder;
            name = (folder.has_filename() ? folder : folder.parent_path()).filename().string();
        }
        break;
    case settings::SaveShareKind::WebDav:
        if (!settings.saveShareUrl.empty()) {
            share = std::make_unique<save_sync::WebDavShare>(
                web_, settings.saveShareUrl, settings.saveShareUser,
                secretOf(secrets_, webDavPasswordSecret));
            name = hostOf(settings.saveShareUrl);
        }
        break;
    }
    if (share == nullptr) {
        sync_->setTargets(shareGroup, {});
        return;
    }
    const std::string id = "share:" + share->where();
    lucent::info("saves", "sharing saves with {} at {}", name, share->where());
    const auto target = std::make_shared<save_sync::ShareTarget>(
        id, name, std::move(share), secretOf(secrets_, sharePassphraseSecret));
    sync_->setTargets(shareGroup, [target] {
        return std::vector<std::shared_ptr<save_sync::SaveTarget>>{target};
    });
}

void SaveSharing::know(const std::vector<library::Game>& games,
                       const library::roms::EmulatorCatalog& catalog) {
    sync_->know(games, catalog);
}

bool SaveSharing::before(const library::Game& game, const std::string& profile,
                         std::function<void()> launch) {
    if (held_) {
        return false;
    }
    if (save_sync::StoreCloud* const cloud = cloudOf(game)) {
        held_ = Held{
            .ticket = cloud->prepare(placed(game)), .cloud = cloud, .launch = std::move(launch)};
    } else if (sync_->sharing(game)) {
        held_ = Held{
            .ticket = sync_->prepare(game, profile), .cloud = nullptr, .launch = std::move(launch)};
    } else {
        return false;
    }
    lucent::info("saves", "{}: syncing saves before it starts", game.title);
    return true;
}

void SaveSharing::playing(std::vector<std::string> gameIds) {
    const std::lock_guard lock{playing_->mutex};
    playing_->gameIds = std::move(gameIds);
}

void SaveSharing::ended(const library::Game& game, const std::string& profile) {
    if (save_sync::StoreCloud* const cloud = cloudOf(game)) {
        cloud->sync(placed(game));
    } else if (sync_->sharing(game)) {
        sync_->sync(game, profile);
    }
}

void SaveSharing::look(const library::Game& game) {
    if (save_sync::StoreCloud* const cloud = cloudOf(game)) {
        cloud->look(placed(game));
    } else {
        sync_->look(game, profiles_.active().id);
    }
}

void SaveSharing::syncNow(const library::Game& game) {
    if (save_sync::StoreCloud* const cloud = cloudOf(game)) {
        cloud->sync(placed(game));
    } else {
        sync_->sync(game, profiles_.active().id);
    }
}

void SaveSharing::keep(const library::Game& game, const std::string& targetId, bool theirs) {
    if (save_sync::StoreCloud* const cloud = cloudOf(game)) {
        cloud->keep(placed(game), theirs);
    } else {
        sync_->keep(game, profiles_.active().id, targetId, theirs);
    }
}

std::vector<save_sync::TargetSaves> SaveSharing::standings(const std::string& gameId) const {
    std::vector<save_sync::TargetSaves> standings = sync_->standings(gameId, profiles_.active().id);
    for (const auto& cloud : clouds_) {
        if (std::optional<save_sync::TargetSaves> standing = cloud->standing(gameId)) {
            standings.push_back(std::move(*standing));
        }
    }
    return standings;
}

bool SaveSharing::syncing(const std::string& gameId) const {
    return sync_->busy(gameId) || std::ranges::any_of(clouds_, [&gameId](const auto& cloud) {
               return cloud->busy(gameId);
           });
}

save_sync::StoreCloud* SaveSharing::cloudOf(const library::Game& game) const {
    const auto found = std::ranges::find_if(clouds_, [&game](const auto& cloud) {
        return cloud->serves(game);
    });
    return found == clouds_.end() ? nullptr : found->get();
}

library::Game SaveSharing::placed(library::Game game) const {
    if (game.windowsInstall && winePrefix_) {
        game.winePrefix = winePrefix_(game);
    }
    return game;
}

void SaveSharing::service() {
    if (news_->exchange(false)) {
        changes_.set(changes_.get() + 1);
    }
    if (!held_) {
        return;
    }
    Held& held = *held_;
    if (!(held.cloud != nullptr ? held.cloud->prepared(held.ticket)
                                : sync_->prepared(held.ticket))) {
        return;
    }
    const std::function<void()> launch = std::move(held.launch);
    held_.reset();
    launch();
}

} // namespace opensu::app
