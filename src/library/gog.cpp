#include "gog.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <stdexcept>

#include <nlohmann/json.hpp>

#include "game_builds.hpp"
#include "gog_builds.hpp"
#include "gog_cloud.hpp"
#include "lucent/log.h"
#include "store_builds.hpp"

namespace opensu::library::gog {
namespace {

using nlohmann::json;

/// One page of the account's games: `{"totalPages": N, "products": [{"id", "title", "image"}]}`.
struct Page {
    int totalPages{0};
    std::vector<Game> games;
};

/// GOG gives images as protocol-relative stems, `//images-N.gog.com/<hash>`, to which a size
/// like `_196.jpg` is appended.
std::string imageStem(const std::string& image) {
    return image.rfind("//", 0) == 0 ? "https:" + image : image;
}

/// The product id as text; GOG sends a number.
std::string productId(const json& product) {
    if (!product.contains("id")) {
        return {};
    }
    const json& id = product["id"];
    return id.is_string() ? id.get<std::string>() : id.dump();
}

Page parsePage(const std::string& body) {
    const json document = json::parse(body, nullptr, false);
    if (!document.is_object() || !document.contains("totalPages") ||
        !document.contains("products") || !document["products"].is_array()) {
        throw std::runtime_error{"GOG's library answer has an unexpected shape"};
    }
    Page page;
    page.totalPages = document.value("totalPages", 0);
    for (const json& product : document["products"]) {
        const std::string title = product.value("title", "");
        const std::string id = productId(product);
        if (title.empty() || id.empty()) {
            continue;
        }
        Game game;
        game.id = "gog:" + id;
        game.source = Source::Gog;
        game.sourceId = id;
        game.title = title;
        game.artworkUrl = imageStem(product.value("image", ""));
        // "worksOn": {"Windows": bool, "Mac": bool, "Linux": bool}
        const json worksOn = product.value("worksOn", json::object());
        game.builds.windows = worksOn.value("Windows", false);
        game.builds.linuxNative = worksOn.value("Linux", false);
        game.builds.mac = worksOn.value("Mac", false);
        page.games.push_back(std::move(game));
    }
    return page;
}

} // namespace

Provider::Provider(TokenStore store, Setup setup)
    : auth_{std::move(store), setup.endpoints, web_}, setup_{std::move(setup)} {
}

void Provider::applyInstall(Game& game, const Installed& install) const {
    game.installed = true;
    game.launch = LaunchSpec{
        .program = setup_.gogdl,
        .args = {"launch", install.path.string(), game.sourceId, "--platform", install.platform}};
    game.windowsInstall = !windowsBuildsNative && install.platform == "windows";
    game.installFolder = install.path;
    game.routes = startRoutes(install, game.sourceId);
    // The install folder name identifies the running game.
    game.processHint = install.path.filename().string();
}

void Provider::applyInstalls(const std::stop_token& stop, Game& game,
                             const std::vector<Installed>& installs,
                             const std::vector<std::string>& headers) const {
    const Game listed = game;
    for (const Installed& install : installs) {
        Game build = listed;
        applyInstall(build, install);
        checkUpdate(stop, build, install, headers);
        checkCloudSaves(stop, build);
        if (game.installed) {
            build.otherBuild = takeInstall(game);
        }
        game = std::move(build);
    }
    if (game.otherBuild && game.windowsInstall) {
        swapBuilds(game);
    }
}

void Provider::checkUpdate(const std::stop_token& stop, Game& game, const Installed& install,
                           const std::vector<std::string>& headers) const {
    // A record older than build tracking is read from the files gogdl left.
    const std::string build =
        install.build.empty() ? installedBuild(install, game.sourceId) : install.build;
    if (build.empty()) {
        return;
    }
    try {
        game.updateAvailable = behind(build, offeredBuild(stop, web_, auth_.endpoints(), headers,
                                                          game.sourceId, install.platform));
    } catch (const std::runtime_error& error) {
        // The listing stands without it; the next catalog load asks again.
        lucent::warn("gog", "no update check for {}: {}", game.title, error.what());
    }
}

void Provider::checkCloudSaves(const std::stop_token& stop, Game& game) const {
    if (!game.windowsInstall) {
        return;
    }
    const std::string client = installedClientId(game.installFolder, game.sourceId);
    if (client.empty()) {
        return;
    }
    try {
        game.cloudSaves = !askCloudLocations(stop, web_, auth_.endpoints(), client).empty();
    } catch (const std::runtime_error& error) {
        lucent::warn("gog", "no cloud saves for {}: {}", game.title, error.what());
    }
}

std::vector<Game> Provider::list(const std::stop_token& stop) {
    const std::vector<std::string> headers{"Authorization: Bearer " + auth_.accessToken(stop)};
    const InstallRecords::All installs = InstallRecords{setup_.paths.records}.all();
    std::vector<Game> games;
    int totalPages = 1;
    for (int page = 1; page <= totalPages; ++page) {
        const std::string url =
            auth_.endpoints().embed +
            "/account/getFilteredProducts?mediaType=1&page=" + std::to_string(page);
        const net::Result<std::string> body = web_.get(stop, url, headers);
        if (body.stopped()) {
            throw RequestStopped{};
        }
        if (!body) {
            throw std::runtime_error{"cannot read the GOG library (" + body.error() + ")"};
        }
        Page parsed = parsePage(*body);
        totalPages = parsed.totalPages;
        for (Game& game : parsed.games) {
            if (const auto builds = installs.find(game.sourceId); builds != installs.end()) {
                applyInstalls(stop, game, builds->second, headers);
            }
        }
        std::ranges::move(parsed.games, std::back_inserter(games));
    }
    lucent::info("gog", "library lists {} games", games.size());
    return games;
}

} // namespace opensu::library::gog
