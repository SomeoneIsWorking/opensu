#include "programs.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include "library/store_builds.hpp"
#include "lucent/log.h"

namespace opensu::plugin::program {
namespace {

/// How long a listing stands: when its plugin does not say, at least, and when it failed.
constexpr std::chrono::seconds listedFor = std::chrono::hours{6};
constexpr std::chrono::seconds listedAtLeast = std::chrono::minutes{1};
constexpr std::chrono::seconds failedFor = std::chrono::minutes{10};

/// The command line a process started with `start` has, which tells the game apart from any other.
std::string hintOf(const StartCommand& start) {
    std::string line = start.program;
    for (const std::string& arg : start.args) {
        line += " " + arg;
    }
    return line;
}

library::Game gameOf(library::Source source, const ListedGame& listed,
                     const std::shared_ptr<const Client>& client) {
    library::Game game;
    game.id = library::key(source) + ":" + listed.id;
    game.source = source;
    game.sourceId = listed.id;
    game.title = listed.title;
    game.versionOf = listed.versionOf;
    game.installed = listed.installed;
    game.updateAvailable = listed.installed && !listed.update.empty();
    game.artworkUrl = listed.cover;
    game.heroUrl = listed.wide;
    game.logoUrl = listed.logo;
    game.developer = listed.developer;
    game.builds.windows = listed.windows;
    if (!listed.installed && !client->can("install")) {
        game.unavailable = std::string{library::label(source)} + " doesn't install games";
    }
    if (!listed.installed || !client->can("launch")) {
        return game;
    }
    game.installFolder = listed.folder;
    game.windowsInstall = listed.windows && !library::windowsBuildsNative;
    game.cloudSaves = listed.cloudSaves && client->can("cloud_saves");
    game.launch.ask = [client, id = listed.id, folder = listed.folder.filename().string()](
                          const std::function<bool()>& stopped) {
        StartCommand start = client->launch(id, stopped);
        library::AskedCommand command{
            .program = start.program,
            .args = start.args,
            .workingDirectory = start.folder,
            .environment = start.environment,
            // A game with a folder of its own is known by it, under Wine too.
            .processHint = folder.empty() ? hintOf(start) : folder};
        return command;
    };
    return game;
}

/// Lists one plugin's games. A listing that fails keeps the one before it, with why.
class PluginLibrary final : public library::Provider {
  public:
    PluginLibrary(library::Source source, std::shared_ptr<const Client> client)
        : source_{source}, client_{std::move(client)} {
    }

    [[nodiscard]] library::Source source() const override {
        return source_;
    }

    [[nodiscard]] std::vector<library::Game> list(const std::stop_token& stop) override {
        notice_.reset();
        again_ = failedFor;
        try {
            std::vector<library::Game> games;
            const Listing listing = client_->list([&stop] {
                return stop.stop_requested();
            });
            games.reserve(listing.games.size());
            for (const ListedGame& listed : listing.games) {
                games.push_back(gameOf(source_, listed, client_));
            }
            lucent::info("plugins", "{} lists {} games", library::label(source_), games.size());
            last_ = std::move(games);
            if (listing.signedOut) {
                notice_ = library::Notice{.text = *listing.signedOut, .signInAgain = true};
            }
            again_ = std::max(listing.againAfter.value_or(listedFor), listedAtLeast);
        } catch (const NotSignedIn&) {
            last_.reset();
            notice_ = library::Notice{.text = {}, .signInAgain = true};
            return {};
        } catch (const SignedOut& out) {
            // What it listed before the sign-in ran out stands.
            notice_ = library::Notice{.text = out.what(), .signInAgain = true};
            return last_.value_or(std::vector<library::Game>{});
        } catch (const std::runtime_error& error) {
            if (stop.stop_requested()) {
                throw library::RequestStopped{};
            }
            const std::string why =
                std::string{library::label(source_)} + " couldn't list its games: " + error.what();
            if (!last_) {
                throw std::runtime_error{why};
            }
            notice_ = library::Notice{.text = why};
        }
        return *last_;
    }

    [[nodiscard]] std::optional<library::Notice> notice() const override {
        return notice_;
    }

    /// Updates and new games come out while openSU runs.
    [[nodiscard]] std::optional<std::chrono::seconds> listAgainIn() const override {
        return again_;
    }

  private:
    library::Source source_;
    std::shared_ptr<const Client> client_;
    std::optional<std::vector<library::Game>> last_;
    std::optional<library::Notice> notice_;
    std::chrono::seconds again_{listedFor};
};

} // namespace

/// The source openSU knows by itself that the plugin `id` for `store` serves; nothing for another.
std::optional<library::Source> knownSource(const std::string& id, const std::string& store) {
    const std::optional<library::Source> known = library::sourceOfKey(store);
    return known && known->info().plugin && id == store ? known : std::nullopt;
}

/// The descriptor of a plugin with a source of its own, and the words it points into.
struct Programs::Named {
    Named(const std::string& id, std::string name, std::string of, bool installs)
        : key{"plugin-" + id}, label{std::move(name)}, store{std::move(of)},
          info{.key = key,
               .label = label,
               .icon = "icons/menu/puzzle.svg",
               .place = library::pluginPlace,
               .versionPlace = library::pluginPlace,
               .cover = library::CoverFrom::Address,
               .store = true,
               .installs = installs,
               .plugin = true,
               .asks = true,
               .gamesOf = store} {
    }
    ~Named() = default;
    Named(const Named&) = delete;
    Named& operator=(const Named&) = delete;
    Named(Named&&) = delete;
    Named& operator=(Named&&) = delete;

    std::string key;
    std::string label;
    std::string store;
    library::SourceInfo info;
};

Programs::Programs() = default;
Programs::~Programs() = default;

void Programs::turnOn(Plugin plugin) {
    const std::string id = plugin.id;
    auto client = std::make_shared<const Client>(std::move(plugin.setup));
    if (!sources_.contains(id)) {
        if (const std::optional<library::Source> known = knownSource(id, plugin.store)) {
            sources_.emplace(id, *known);
        } else {
            named_.push_back(std::make_unique<Named>(
                id, std::move(plugin.name), std::move(plugin.store), client->can("install")));
            sources_.emplace(id, library::Source{named_.back()->info});
        }
    }
    on_[id] = std::move(client);
}

void Programs::turnOff(const std::string& id) {
    on_.erase(id);
}

std::vector<std::unique_ptr<library::Provider>> Programs::providers() const {
    std::vector<std::unique_ptr<library::Provider>> all;
    for (const auto& [id, client] : on_) {
        if (client->can("library")) {
            all.push_back(std::make_unique<PluginLibrary>(sources_.at(id), client));
        }
    }
    return all;
}

std::vector<library::Source> Programs::sources() const {
    std::vector<library::Source> all;
    all.reserve(on_.size());
    for (const auto& [id, client] : on_) {
        all.push_back(sources_.at(id));
    }
    return all;
}

std::optional<library::Source> Programs::sourceOf(const std::string& id) const {
    const auto found = sources_.find(id);
    return found == sources_.end() ? std::nullopt : std::optional{found->second};
}

std::optional<library::Source> Programs::claimsIn(library::Source store) const {
    for (const auto& [id, client] : on_) {
        const library::Source source = sources_.at(id);
        if ((source == store || source.info().gamesOf == store.info().key) &&
            client->can("claim")) {
            return source;
        }
    }
    return std::nullopt;
}

std::shared_ptr<const Client> Programs::clientOf(library::Source source) const {
    for (const auto& [id, client] : on_) {
        if (sources_.at(id) == source) {
            return client;
        }
    }
    return nullptr;
}

} // namespace opensu::plugin::program
