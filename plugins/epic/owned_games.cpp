#include "owned_games.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <thread>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "fileio/read_whole.hpp"
#include "lucent/log.h"

namespace opensu::epic {
namespace {

using nlohmann::json;

constexpr std::size_t largestAnswer = std::size_t{64} * 1024 * 1024;
constexpr std::size_t askedAtOnce = 8;
constexpr std::chrono::milliseconds progressEvery{500};
/// The Unreal Engine's own content is under this name; none of it is a game.
constexpr std::string_view engineSpace = "ue";

#if defined(__APPLE__)
constexpr std::array<std::string_view, 2> systems{"Mac", "Windows"};
#else
constexpr std::array<std::string_view, 1> systems{"Windows"};
#endif

/// The pictures of a game, best first.
constexpr std::array<std::string_view, 2> coverKinds{"DieselGameBoxTall", "OfferImageTall"};
constexpr std::array<std::string_view, 2> wideKinds{"DieselGameBox", "OfferImageWide"};
constexpr std::array<std::string_view, 1> logoKinds{"DieselGameBoxLogo"};

std::string textAt(const json& document, const char* field) {
    const auto found = document.find(field);
    return found != document.end() && found->is_string() ? found->get<std::string>()
                                                         : std::string{};
}

/// The address of the item's first picture of one of `kinds`; some of Epic's have spaces in them.
std::string pictureOf(const json& item, std::span<const std::string_view> kinds) {
    const auto pictures = item.find("keyImages");
    if (pictures == item.end() || !pictures->is_array()) {
        return {};
    }
    for (const std::string_view kind : kinds) {
        for (const json& picture : *pictures) {
            if (!picture.is_object() || textAt(picture, "type") != kind) {
                continue;
            }
            std::string address = textAt(picture, "url");
            for (std::size_t at = address.find(' '); at != std::string::npos;
                 at = address.find(' ', at)) {
                address.replace(at, 1, "%20");
            }
            if (address.starts_with("https://")) {
                return address;
            }
        }
    }
    return {};
}

bool isGame(const json& item) {
    if (const auto main = item.find("mainGameItem"); main != item.end() && !main->is_null()) {
        return false;
    }
    const auto categories = item.find("categories");
    return categories != item.end() && categories->is_array() &&
           std::ranges::any_of(*categories, [](const json& category) {
               return category.is_object() && textAt(category, "path") == "games";
           });
}

json kept(const CatalogEntry& entry, const std::string& build) {
    return {{"build", build},        {"title", entry.title}, {"developer", entry.developer},
            {"cover", entry.cover},  {"wide", entry.wide},   {"logo", entry.logo},
            {"run_by", entry.runBy}, {"game", entry.game}};
}

/// What is kept of `asset`; nothing when it is of another build.
std::optional<CatalogEntry> keptOf(const json& catalog, const Asset& asset) {
    const auto found = catalog.find(asset.app);
    if (found == catalog.end() || !found->is_object() || textAt(*found, "build") != asset.build) {
        return std::nullopt;
    }
    return CatalogEntry{.title = textAt(*found, "title"),
                        .developer = textAt(*found, "developer"),
                        .cover = textAt(*found, "cover"),
                        .wide = textAt(*found, "wide"),
                        .logo = textAt(*found, "logo"),
                        .game = found->value("game", false),
                        .runBy = textAt(*found, "run_by")};
}

} // namespace

std::vector<Asset> readAssets(std::string_view answer) {
    const json list = json::parse(answer, nullptr, false);
    if (!list.is_array()) {
        throw std::runtime_error{"Epic's list of games cannot be read."};
    }
    std::vector<Asset> assets;
    for (const json& entry : list) {
        if (!entry.is_object()) {
            continue;
        }
        Asset asset{.app = textAt(entry, "appName"),
                    .build = textAt(entry, "buildVersion"),
                    .space = textAt(entry, "namespace"),
                    .item = textAt(entry, "catalogItemId")};
        if (!asset.app.empty() && !asset.item.empty() && asset.space != engineSpace) {
            assets.push_back(std::move(asset));
        }
    }
    return assets;
}

CatalogEntry readEntry(std::string_view answer, const std::string& item) {
    const json items = json::parse(answer, nullptr, false);
    if (!items.is_object()) {
        throw std::runtime_error{"Epic's catalogue cannot be read."};
    }
    const auto found = items.find(item);
    if (found == items.end() || !found->is_object()) {
        return {};
    }
    CatalogEntry entry{.title = textAt(*found, "title"),
                       .developer = textAt(*found, "developer"),
                       .cover = pictureOf(*found, coverKinds),
                       .wide = pictureOf(*found, wideKinds),
                       .logo = pictureOf(*found, logoKinds),
                       .game = isGame(*found),
                       .runBy = {}};
    const json::json_pointer runBy{"/customAttributes/ThirdPartyManagedApp/value"};
    if (found->contains(runBy) && found->at(runBy).is_string()) {
        entry.runBy = found->at(runBy).get<std::string>();
    }
    return entry;
}

std::string OwnedGames::get(const std::stop_token& stop, const std::string& url,
                            const std::string& signIn) const {
    net::Result<net::WebClient::Answer> answer =
        web_.request(stop, url, {std::string{userAgent}, signIn}, {.maxBody = largestAnswer});
    if (answer.stopped()) {
        throw Stopped{};
    }
    if (!answer) {
        throw std::runtime_error{"Epic did not answer (" + answer.error() + ")."};
    }
    if (answer->status == 401) {
        throw SignedOut{"Epic no longer takes the sign-in. Sign in again."};
    }
    if (answer->status == 404) {
        // The catalogue no longer has the item.
        return "{}";
    }
    if (answer->status != 200) {
        throw std::runtime_error{"Epic did not answer (HTTP " + std::to_string(answer->status) +
                                 ")."};
    }
    return std::move(answer->body);
}

std::vector<OwnedGame> OwnedGames::ask(const std::stop_token& stop,
                                       const Progress& progress) const {
    const std::string signIn = session_.header(stop);
    std::map<std::string, Asset> assets;
    for (const std::string_view system : systems) {
        for (Asset& asset : readAssets(get(stop,
                                           hosts_.launcher + "/launcher/api/public/assets/" +
                                               std::string{system} + "?label=Live",
                                           signIn))) {
            // The system's own build before a Windows one.
            asset.system = system;
            std::string app = asset.app;
            assets.try_emplace(std::move(app), std::move(asset));
        }
    }
    std::string unread;
    json catalog = json::parse(fileio::readWhole(file_, unread).value_or("{}"), nullptr, false);
    if (!catalog.is_object()) {
        catalog = json::object();
    }

    std::vector<OwnedGame> games;
    std::vector<std::size_t> unknown;
    for (auto& [app, asset] : assets) {
        std::optional<CatalogEntry> entry = keptOf(catalog, asset);
        if (!entry) {
            unknown.push_back(games.size());
        }
        games.push_back({.asset = std::move(asset), .entry = std::move(entry).value_or({})});
    }

    std::mutex mutex;
    std::condition_variable news;
    std::atomic<std::size_t> next{0};
    std::size_t done = 0;
    std::size_t running = std::min(askedAtOnce, unknown.size());
    std::string failure;
    std::vector<bool> known(games.size());
    std::vector<std::jthread> workers;
    workers.reserve(running);
    for (std::size_t i = running; i > 0; --i) {
        workers.emplace_back([&] {
            for (std::size_t at = next++; at < unknown.size() && !stop.stop_requested();
                 at = next++) {
                OwnedGame& game = games[unknown[at]];
                std::string why;
                try {
                    game.entry =
                        readEntry(get(stop,
                                      hosts_.catalog + "/catalog/api/shared/namespace/" +
                                          net::percentEncode(game.asset.space) +
                                          "/bulk/items?id=" + net::percentEncode(game.asset.item) +
                                          "&includeMainGameDetails=true&country=US&locale=en",
                                      signIn),
                                  game.asset.item);
                } catch (const std::exception& error) {
                    why = error.what();
                }
                const std::scoped_lock lock{mutex};
                ++done;
                if (why.empty()) {
                    known[unknown[at]] = true;
                } else {
                    failure = why;
                }
            }
            const std::scoped_lock lock{mutex};
            --running;
            news.notify_all();
        });
    }
    for (bool over = false; !over;) {
        std::size_t in = 0;
        {
            std::unique_lock lock{mutex};
            over = news.wait_for(lock, progressEvery, [&running] {
                return running == 0;
            });
            in = done;
        }
        progress(in, unknown.size());
    }
    workers.clear();
    if (stop.stop_requested()) {
        throw Stopped{};
    }

    for (const std::size_t at : unknown) {
        if (known[at]) {
            catalog[games[at].asset.app] = kept(games[at].entry, games[at].asset.build);
        }
    }
    if (!unknown.empty()) {
        std::string error;
        if (!fileio::writeWhole(file_, catalog.dump(), error)) {
            lucent::warn("epic", "the catalogue's answers are not kept: {}", error);
        }
    }
    if (!failure.empty()) {
        // Without them the list would lose games; what came is kept for the next time.
        throw std::runtime_error{failure};
    }
    std::erase_if(games, [](const OwnedGame& game) {
        return !game.entry.game || game.entry.title.empty() || !game.entry.runBy.empty();
    });
    std::ranges::sort(games, {}, [](const OwnedGame& game) {
        return game.entry.title;
    });
    return games;
}

} // namespace opensu::epic
