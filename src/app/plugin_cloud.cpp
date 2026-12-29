#include "plugin_cloud.hpp"

#include <stdexcept>
#include <utility>

#include "library/gog_cloud.hpp"

namespace opensu::app {
namespace {

using plugin::program::Client;

save_sync::CloudSaveSet setOf(plugin::program::CloudSet set) {
    return {.mark = std::move(set.mark), .modified = set.modified, .bytes = set.bytes};
}

/// What `work` answers for the saves of `game`; nothing, with `error`, when it fails.
template <typename Work>
auto asked(const std::shared_ptr<const Client>& plugin, const std::stop_token& stop,
           const library::Game& game, std::string& error, const Work& work)
    -> std::optional<decltype(work(*plugin, Client::Saves{}, plugin::program::Stopped{}))> {
    if (plugin == nullptr) {
        error = "its plugin is off";
        return std::nullopt;
    }
    Client::Saves saves{.game = game.sourceId};
    if (game.windowsInstall) {
        saves.userFolder = library::gog::windowsUserFolder(game.winePrefix);
        if (saves.userFolder.empty()) {
            error = "its Wine prefix is made when it first starts";
            return std::nullopt;
        }
    }
    try {
        return work(*plugin, saves, [&stop] {
            return stop.stop_requested();
        });
    } catch (const std::runtime_error& failed) {
        error = failed.what();
        return std::nullopt;
    }
}

} // namespace

void PluginCloud::use(std::shared_ptr<const Client> plugin) {
    const std::lock_guard lock{mutex_};
    plugin_ = std::move(plugin);
}

std::shared_ptr<const Client> PluginCloud::plugin() const {
    const std::lock_guard lock{mutex_};
    return plugin_;
}

bool PluginCloud::serves(const library::Game& game) const {
    return game.source == source_ && game.installed && game.cloudSaves && plugin() != nullptr;
}

std::optional<save_sync::CloudLook>
PluginCloud::look(const std::stop_token& stop, const library::Game& game, std::string& error) {
    return asked(plugin(), stop, game, error,
                 [](const Client& plugin, const Client::Saves& saves,
                    const plugin::program::Stopped& stopped) {
                     plugin::program::CloudStanding standing = plugin.cloudLook(saves, stopped);
                     save_sync::CloudLook seen{.folders = {},
                                               .cloud = setOf(std::move(standing.set))};
                     for (plugin::program::CloudStanding::Folder& each : standing.folders) {
                         seen.folders.push_back(
                             {.name = std::move(each.name), .folder = std::move(each.folder)});
                     }
                     return seen;
                 });
}

std::optional<save_sync::CloudSaveSet> PluginCloud::take(const std::stop_token& stop,
                                                         const library::Game& game,
                                                         const save_sync::CloudLook& seen,
                                                         std::string& error) {
    return asked(plugin(), stop, game, error,
                 [&seen](const Client& plugin, const Client::Saves& saves,
                         const plugin::program::Stopped& stopped) {
                     return setOf(plugin.cloudTake(saves, seen.cloud.mark, stopped));
                 });
}

bool PluginCloud::copy(const std::stop_token& stop, const library::Game& game,
                       const save_sync::CloudLook& seen, const std::filesystem::path& into,
                       std::string& error) {
    return asked(plugin(), stop, game, error,
                 [&seen, &into](const Client& plugin, const Client::Saves& saves,
                                const plugin::program::Stopped& stopped) {
                     return setOf(plugin.cloudCopy(saves, seen.cloud.mark, into, stopped));
                 })
        .has_value();
}

std::optional<save_sync::CloudSaveSet> PluginCloud::give(const std::stop_token& stop,
                                                         const library::Game& game,
                                                         const save_sync::CloudLook& seen,
                                                         std::string& error) {
    return asked(plugin(), stop, game, error,
                 [&seen](const Client& plugin, const Client::Saves& saves,
                         const plugin::program::Stopped& stopped) {
                     return setOf(plugin.cloudGive(saves, seen.cloud.mark, stopped));
                 });
}

} // namespace opensu::app
