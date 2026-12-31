#include "remote_library.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <set>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"

namespace opensu::lan {
namespace {

bool sameListing(const library::Game& a, const library::Game& b) {
    return a.id == b.id && a.title == b.title && a.hostName == b.hostName &&
           a.artwork == b.artwork && a.icon == b.icon && a.artworkWide == b.artworkWide &&
           a.logo == b.logo && a.playingAs == b.playingAs && a.seats == b.seats &&
           a.runningSince == b.runningSince && a.hostOnline == b.hostOnline &&
           a.matchAs == b.matchAs && a.remote == b.remote && a.unavailable == b.unavailable;
}

/// `file` relative to the cache `folder` it sits in, so the listing survives that folder moving.
std::string savedPath(const std::filesystem::path& file, const std::filesystem::path& folder) {
    const std::filesystem::path relative = file.lexically_relative(folder);
    return (relative.empty() || *relative.begin() == ".." ? file : relative).generic_string();
}

std::filesystem::path loadedPath(const std::string& saved, const std::filesystem::path& folder) {
    const std::filesystem::path file = saved;
    return file.empty() || file.is_absolute() ? file : folder / file;
}

library::Game savedGame(const nlohmann::json& entry, const std::filesystem::path& folder) {
    library::Game game;
    game.id = entry.at("id").get<std::string>();
    game.source = library::Source::Remote;
    game.sourceId = entry.at("sourceId").get<std::string>();
    game.title = entry.at("title").get<std::string>();
    game.versionOf = entry.value("versionOf", std::string{});
    game.portName = entry.value("label", std::string{});
    game.hostId = entry.at("hostId").get<std::string>();
    game.hostName = entry.at("hostName").get<std::string>();
    game.hostOnline = false;
    game.installed = true;
    game.artwork = loadedPath(entry.at("artwork").get<std::string>(), folder);
    game.icon = loadedPath(entry.value("icon", std::string{}), folder);
    game.artworkWide = loadedPath(entry.value("wide", std::string{}), folder);
    game.logo = loadedPath(entry.value("logo", std::string{}), folder);
    game.remote = library::RemoteVersion{.platform = entry.value("platform", std::string{}),
                                         .source = entry.value("source", std::string{}),
                                         .option = entry.value("option", std::string{}),
                                         .home = std::nullopt,
                                         .runner = entry.value("runner", std::string{}),
                                         .runnerId = entry.value("runnerId", std::string{}),
                                         .runnerBuiltIn = entry.value("runnerBuiltIn", false)};
    if (const auto home = entry.find("home"); home != entry.end() && home->is_number_unsigned()) {
        game.remote.home = home->get<std::size_t>();
    }
    return game;
}

class RemoteProvider final : public library::Provider {
  public:
    explicit RemoteProvider(std::shared_ptr<const RemoteLibrary> library)
        : library_{std::move(library)} {
    }

    [[nodiscard]] library::Source source() const override {
        return library::Source::Remote;
    }

    [[nodiscard]] std::vector<library::Game> list(const std::stop_token& /*stop*/) override {
        return library_->games();
    }

  private:
    std::shared_ptr<const RemoteLibrary> library_;
};

} // namespace

std::vector<library::Game> remoteVersions(const Peer& host, const wire::ListedGame& listed,
                                          const RemotePictures& pictures,
                                          const std::string& hosting,
                                          std::optional<std::size_t> home, std::string_view self) {
    library::Game game;
    game.id = "lan:" + host.id + ":" + listed.id;
    game.source = library::Source::Remote;
    game.sourceId = listed.id;
    game.title = listed.title;
    game.versionOf = listed.versionOf;
    game.portName = listed.label;
    game.hostId = host.id;
    game.hostName = host.name;
    game.playingAs = listed.seats.profiles;
    game.seats = library::HostSeats{.there = listed.seats.atHost, .full = listed.seats.full};
    for (const wire::Seats::Device& device : listed.seats.devices) {
        if (device.id == self) {
            game.seats.here = true;
        } else {
            game.seats.on.push_back(device.name);
        }
    }
    if (listed.since != 0) {
        game.runningSince =
            std::chrono::system_clock::time_point{std::chrono::seconds{listed.since}};
    }
    game.matchAs = listed.match;
    game.remote = library::RemoteVersion{.platform = listed.platform,
                                         .source = listed.source,
                                         .option = {},
                                         .home = home,
                                         .runner = listed.runner,
                                         .runnerId = listed.runnerId,
                                         .runnerBuiltIn = listed.runnerBuiltIn};
    game.installed = true;
    game.artwork = pictures.cover;
    game.icon = pictures.icon;
    game.artworkWide = pictures.wide;
    game.logo = pictures.logo;
    if (!hosting.empty()) {
        game.unavailable = host.name + " cannot stream it: " + hosting;
    }
    if (listed.options.size() <= 1) {
        game.remote.option = listed.options.empty() ? std::string{} : listed.options.front();
        return {std::move(game)};
    }
    std::vector<library::Game> versions;
    for (const std::string& option : listed.options) {
        library::Game version = game;
        version.id += "#" + option;
        version.remote.option = option;
        versions.push_back(std::move(version));
    }
    return versions;
}

RemoteLibrary::RemoteLibrary(std::filesystem::path file) : file_{std::move(file)} {
    std::ifstream in{file_};
    if (!in) {
        return;
    }
    try {
        for (const nlohmann::json& entry : nlohmann::json::parse(in)) {
            games_.push_back(savedGame(entry, file_.parent_path()));
        }
    } catch (const nlohmann::json::exception& failure) {
        lucent::warn("lan", "{} cannot be read: {}", file_.string(), failure.what());
        games_.clear();
    }
}

void RemoteLibrary::save() const {
    if (file_.empty()) {
        return;
    }
    nlohmann::json list = nlohmann::json::array();
    const std::filesystem::path folder = file_.parent_path();
    for (const library::Game& game : games_) {
        list.push_back({{"id", game.id},
                        {"sourceId", game.sourceId},
                        {"title", game.title},
                        {"versionOf", game.versionOf},
                        {"label", game.portName},
                        {"hostId", game.hostId},
                        {"hostName", game.hostName},
                        {"artwork", savedPath(game.artwork, folder)},
                        {"icon", savedPath(game.icon, folder)},
                        {"wide", savedPath(game.artworkWide, folder)},
                        {"logo", savedPath(game.logo, folder)},
                        {"platform", game.remote.platform},
                        {"source", game.remote.source},
                        {"option", game.remote.option},
                        {"runner", game.remote.runner},
                        {"runnerId", game.remote.runnerId},
                        {"runnerBuiltIn", game.remote.runnerBuiltIn}});
        if (game.remote.home) {
            list.back()["home"] = *game.remote.home;
        }
    }
    if (std::string error; !fileio::writeWhole(file_, list.dump() + "\n", error)) {
        lucent::warn("lan", "{} cannot be written: {}", file_.string(), error);
    }
}

std::vector<library::Game> RemoteLibrary::games() const {
    const std::lock_guard lock{mutex_};
    return games_;
}

bool RemoteLibrary::replace(std::vector<library::Game> games) {
    const std::lock_guard lock{mutex_};
    const bool same = std::ranges::equal(games, games_, sameListing);
    games_ = std::move(games);
    if (!same) {
        save();
    }
    return !same;
}

bool RemoteLibrary::update(Answers online, const std::vector<Peer>& paired) {
    std::vector<library::Game> listed = std::move(online.games);
    for (library::Game& game : games()) {
        if (!online.hosts.contains(game.hostId) &&
            std::ranges::find(paired, game.hostId, &Peer::id) != paired.end()) {
            game.hostOnline = false;
            game.playingAs.clear();
            game.seats = {};
            game.runningSince.reset();
            listed.push_back(std::move(game));
        }
    }
    return replace(std::move(listed));
}

std::unique_ptr<library::Provider> remoteProvider(std::shared_ptr<const RemoteLibrary> library) {
    return std::make_unique<RemoteProvider>(std::move(library));
}

} // namespace opensu::lan
