// A made-up Epic on loopback: its sign-in page, the sign-ins it grants, one account's builds and
// what the catalogue says of them. No game, name or picture in it is Epic's.
#pragma once

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "epic_build.hpp"
#include "loopback_server.hpp"
#include "plugins/epic/hosts.hpp"

namespace opensu::test {

class EpicServer {
  public:
    EpicServer()
        : server_{[this](const lucent::http::Request& request) {
              return answer(request);
          }} {
        own("Lantern", "Lantern Keep", "1.0",
            {{"developer", "Made Up Games"},
             {"customAttributes",
              {{"CloudSaveFolder", {{"value", "{AppData}/Lantern/{EpicID}"}}},
               {"CloudIncludeList", {{"value", "*.sav"}}}}}});
        own("Tidewater", "Tidewater", "2.3");
        own("LanternDlc", "Lantern Keep: The Cellar", "1.0",
            {{"mainGameItem", {{"id", "lantern-item"}}}});
        own("Tool", "Level Maker", "5", {{"categories", {{{"path", "software"}}}}});
        own("Elsewhere", "Played Elsewhere", "1",
            {{"customAttributes", {{"ThirdPartyManagedApp", {{"value", "Other Launcher"}}}}}});
        assets_.push_back({{"appName", "Rocks"},
                           {"buildVersion", "1"},
                           {"namespace", "ue"},
                           {"catalogItemId", "rocks-item"}});
    }

    [[nodiscard]] epic::Hosts hosts() const {
        const std::string base = server_.base();
        return {.web = base,
                .account = base,
                .launcher = base,
                .catalog = base,
                .store = base,
                .storage = base};
    }

    /// The code the sign-in page ends on.
    static constexpr const char* code = "0123456789abcdef";

    /// Takes a sign-in another run of the server gave.
    void takeAnySignIn() {
        const std::scoped_lock lock{mutex_};
        anySignIn_ = true;
    }
    /// `told` is called when an order of "Moor" (offer "moor-offer" in "giveaway") is placed; the
    /// account owns it from then on.
    void onOrder(std::function<void()> told) {
        const std::scoped_lock lock{mutex_};
        ordered_ = std::move(told);
    }
    void giveMoor() {
        const std::scoped_lock lock{mutex_};
        ownMoor();
    }
    /// The players' cloud lies in `folder`, for the next run of the server too.
    void keepCloudIn(const std::filesystem::path& folder) {
        const std::scoped_lock lock{mutex_};
        cloudFolder_ = folder;
        if (!std::filesystem::is_directory(folder)) {
            return;
        }
        for (const auto& entry : std::filesystem::recursive_directory_iterator{folder}) {
            if (entry.is_regular_file()) {
                std::ifstream in{entry.path(), std::ios::binary};
                cloud_[entry.path().lexically_relative(folder).generic_string()] =
                    std::string{std::istreambuf_iterator<char>{in}, {}};
            }
        }
    }
    /// What the cloud holds, by "<app>/<path>".
    [[nodiscard]] std::map<std::string, std::string> cloud() const {
        const std::scoped_lock lock{mutex_};
        return cloud_;
    }
    /// Damages `path` in the cloud.
    void damageCloud(const std::string& path) {
        const std::scoped_lock lock{mutex_};
        cloud_.at(path).back() = static_cast<char>(cloud_.at(path).back() + 1);
    }
    /// The next sign-ins last `seconds`.
    void grantFor(int seconds) {
        const std::scoped_lock lock{mutex_};
        lasts_ = seconds;
    }
    /// Ends every sign-in, as a changed password does.
    void endSignIns() {
        const std::scoped_lock lock{mutex_};
        access_.clear();
        refresh_.clear();
    }
    using Files = std::vector<std::pair<std::string, std::string>>;

    /// A build of `app` came out, of `files` when there are any; the first starts it.
    void release(const std::string& app, const std::string& build, const Files& files = {}) {
        const std::scoped_lock lock{mutex_};
        if (!files.empty()) {
            const EpicBuild made{build, files, "-made-up \"two words\""};
            cdn_["/cdn/" + app + "/" + build + ".manifest"] = made.manifest();
            for (const auto& [place, bytes] : made.chunks()) {
                cdn_[std::string{"/cdn/"}.append(app).append("/").append(place)] = bytes;
            }
            manifests_[app] = "/cdn/" + app + "/" + build + ".manifest";
        }
        const auto found = std::ranges::find_if(assets_, [&app](const nlohmann::json& asset) {
            return asset["appName"] == app;
        });
        (*found)["buildVersion"] = build;
    }
    /// The catalogue answers `count` requests with an error.
    void failCatalog(int count) {
        const std::scoped_lock lock{mutex_};
        failing_ = count;
    }
    /// The next `count` chunks are sent damaged.
    void damage(int count) {
        const std::scoped_lock lock{mutex_};
        damaged_ = count;
    }
    /// The chunks sent since this was asked before.
    [[nodiscard]] int chunksSent() {
        const std::scoped_lock lock{mutex_};
        return std::exchange(chunksSent_, 0);
    }
    [[nodiscard]] int catalogAsked() const {
        const std::scoped_lock lock{mutex_};
        return catalogAsked_;
    }
    [[nodiscard]] int granted() const {
        const std::scoped_lock lock{mutex_};
        return granted_;
    }

  private:
    void own(const std::string& app, const std::string& title, const std::string& build,
             const nlohmann::json& more = nlohmann::json::object()) {
        std::string item = app;
        std::ranges::transform(item, item.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        item += "-item";
        assets_.push_back({{"appName", app},
                           {"buildVersion", build},
                           {"labelName", "Live-Windows"},
                           {"namespace", "made-up"},
                           {"catalogItemId", item}});
        nlohmann::json entry{
            {"id", item},
            {"title", title},
            {"categories", {{{"path", "games"}}, {{"path", "applications"}}}},
            {"keyImages",
             {{{"type", "Thumbnail"}, {"url", "https://example.invalid/small.png"}},
              {{"type", "DieselGameBoxTall"},
               {"url", "https://example.invalid/" + app + " tall.png"}},
              {{"type", "DieselGameBox"}, {"url", "https://example.invalid/" + app + ".png"}}}}};
        entry.update(more);
        items_[item] = std::move(entry);
    }

    void ownMoor() {
        own("Moor", "The Long Moor", "1.0");
        assets_.back()["namespace"] = "giveaway";
    }

    /// A page of `text` that goes on to `next`, an address in a script, after four seconds.
    static lucent::http::Response page(const std::string& text, const std::string& next) {
        return lucent::http::Response::binary(
            200, "OK", "text/html; charset=utf-8",
            "<title>Made-up store</title><body style='font:40px sans-serif;margin:3em'>"
            "<h1>A made-up store</h1><p>" +
                text + "</p><script>setTimeout(()=>{location=" + next + "},4000)</script>");
    }

    nlohmann::json grant() {
        const std::string number = std::to_string(++granted_);
        access_.insert("ACCESS-" + number);
        refresh_ = "REFRESH-" + number;
        return {{"access_token", "ACCESS-" + number},
                {"refresh_token", refresh_},
                {"expires_in", lasts_},
                {"refresh_expires", 86400},
                {"account_id", "made-up-id"},
                {"displayName", "MadeUpPlayer"}};
    }

    lucent::http::Response fromCdn(const std::string& path, const std::string& query) {
        const auto found = cdn_.find(path);
        const bool manifest = path.ends_with(".manifest");
        if (found == cdn_.end() || (manifest && query != "token=made-up")) {
            return reply(403, "");
        }
        std::string bytes = found->second;
        if (!manifest) {
            ++chunksSent_;
            if (damaged_ > 0) {
                --damaged_;
                bytes.back() = static_cast<char>(bytes.back() + 1);
            }
        }
        return lucent::http::Response::binary(200, "OK", "application/octet-stream", bytes);
    }

    lucent::http::Response offerOf(const std::string& path) const {
        using nlohmann::json;
        const std::size_t name = path.find("/app/") + 5;
        const auto found = manifests_.find(path.substr(name, path.find('/', name) - name));
        if (found == manifests_.end()) {
            return reply(200, R"({"elements":[]})");
        }
        const json params{{{"name", "token"}, {"value", "made-up"}}};
        const json manifests{{{"uri", server_.base() + "/gone" + found->second}},
                             {{"uri", server_.base() + found->second}, {"queryParams", params}}};
        return reply(200, json{{"elements", {{{"manifests", manifests}}}}}.dump());
    }

    /// Epic's signed links into the cloud, which need no sign-in.
    lucent::http::Response stored(const lucent::http::Request& request, const std::string& name) {
        if (request.method == "PUT") {
            cloud_[name] = std::string{request.body};
            if (!cloudFolder_.empty()) {
                const std::filesystem::path file = cloudFolder_ / name;
                std::filesystem::create_directories(file.parent_path());
                std::ofstream{file, std::ios::binary} << request.body;
            }
            return reply(200, "");
        }
        const auto found = cloud_.find(name);
        return found == cloud_.end() ? reply(404, "")
                                     : lucent::http::Response::binary(
                                           200, "OK", "application/octet-stream", found->second);
    }
    /// What the cloud holds of a game, or links to put the files asked for.
    lucent::http::Response cloudOf(const lucent::http::Request& request,
                                   const std::string& app) const {
        using nlohmann::json;
        json files = json::object();
        const auto linked = [&](const std::string& path) {
            const std::string link = server_.base() + "/cloud/" + app + "/" + path;
            files["made-up-id/" + app + "/" + path] = {
                {"readLink", link}, {"writeLink", link}, {"lastModified", "2026-01-02T03:04:05Z"}};
        };
        if (request.method == "POST") {
            for (const json& path : json::parse(request.body).at("files")) {
                linked(path.get<std::string>());
            }
        } else {
            for (const auto& [name, bytes] : cloud_) {
                if (name.starts_with(app + "/")) {
                    linked(name.substr(app.size() + 1));
                }
            }
        }
        return reply(200, json{{"files", files}}.dump());
    }

    static lucent::http::Response achievements() {
        return reply(200, R"({"data":{
            "Achievement":{"productAchievementsRecordBySandbox":{"achievements":[
                {"achievement":{"name":"won","hidden":false,"unlockedDisplayName":"Winner",
                 "lockedDisplayName":"Win","unlockedDescription":"You won",
                 "lockedDescription":"Win once","unlockedIconLink":"https://example.invalid/won",
                 "lockedIconLink":"https://example.invalid/won-grey"}},
                {"achievement":{"name":"egg","hidden":true,"unlockedDisplayName":"The egg",
                 "lockedDisplayName":"???","unlockedDescription":"Found it",
                 "lockedDescription":"???","unlockedIconLink":null,"lockedIconLink":null}}]}},
            "PlayerAchievement":{"playerAchievementGameRecordsBySandbox":{"records":[
                {"playerAchievements":[{"playerAchievement":{"achievementName":"won",
                 "unlocked":true,"unlockDate":"2026-01-02T03:04:05.000Z"}}]}]}}}})");
    }

    lucent::http::Response answer(const lucent::http::Request& request) {
        using nlohmann::json;
        const std::string path{request.path()};
        const std::string query{request.query()};
        const std::scoped_lock lock{mutex_};
        if (path == "/id/login") {
            return page("Signing MadeUpPlayer in...",
                        "new URLSearchParams(location.search).get('redirectUrl')");
        }
        if (path == "/id/exchange") {
            const bool right = query.find("exchangeCode=GAME-CODE&") == 0;
            return page(right ? "Signed in with the code" : "Who are you?",
                        "new URLSearchParams(location.search).get('redirectUrl')");
        }
        if (path == "/store/purchase") {
            return query.find("offers=1-giveaway-moor-offer&") == std::string::npos
                       ? reply(404, "{}")
                       : page("The Long Moor: 0.00. Placing the order...", "'/ordered'");
        }
        if (path == "/ordered") {
            if (std::ranges::none_of(assets_, [](const nlohmann::json& asset) {
                    return asset["appName"] == "Moor";
                })) {
                ownMoor();
                if (ordered_) {
                    ordered_();
                }
            }
            return reply(200, R"("Thank you for your order.")");
        }
        if (path == "/id/api/redirect") {
            return reply(
                200,
                json{{"redirectUrl", "https://localhost/"}, {"authorizationCode", code}}.dump());
        }
        if (path == "/account/api/oauth/token") {
            const bool right =
                request.body.find("grant_type=authorization_code&code=" + std::string{code}) == 0 ||
                request.body.find("grant_type=exchange_code&exchange_code=GAME-CODE&") == 0 ||
                (!refresh_.empty() &&
                 request.body.find("grant_type=refresh_token&refresh_token=" + refresh_ + "&") ==
                     0);
            return right ? reply(200, grant().dump())
                         : reply(400, json{{"errorCode", "errors.made.up"},
                                           {"errorMessage", "that is not a code"}}
                                          .dump());
        }
        if (path.starts_with("/cdn/")) {
            return fromCdn(path, query);
        }
        if (path.starts_with("/cloud/")) {
            return stored(request, path.substr(7));
        }
        const std::string signIn{request.header("Authorization").value_or("")};
        if (!signIn.starts_with("bearer ") ||
            (!anySignIn_ && !access_.contains(signIn.substr(7)))) {
            return reply(401, "{}");
        }
        if (path.starts_with("/account/api/oauth/sessions/kill/")) {
            access_.erase(signIn.substr(7));
            refresh_.clear();
            return reply(204, "");
        }
        if (constexpr std::string_view saves = "/api/v1/access/egstore/savesync/made-up-id/";
            path.starts_with(saves)) {
            return cloudOf(request, path.substr(saves.size(), path.size() - saves.size() - 1));
        }
        if (path == "/graphql") {
            return request.body.find("\"sandbox\":\"made-up\"") != std::string::npos &&
                           request.body.find("\"account\":\"made-up-id\"") != std::string::npos
                       ? achievements()
                       : reply(500, "");
        }
        if (path == "/account/api/oauth/exchange") {
            return reply(200, json{{"code", "GAME-CODE"}, {"expiresInSeconds", 300}}.dump());
        }
        if (path.starts_with(
                "/launcher/api/public/assets/v2/platform/Windows/namespace/made-up/")) {
            return offerOf(path);
        }
        if (path == "/launcher/api/public/assets/Windows") {
            return reply(200, json(assets_).dump());
        }
        if (path.starts_with("/catalog/api/shared/namespace/") && path.ends_with("/bulk/items")) {
            ++catalogAsked_;
            if (failing_ > 0) {
                --failing_;
                return reply(503, "{}");
            }
            const std::string id = query.substr(3, query.find('&') - 3);
            json found = json::object();
            if (const auto item = items_.find(id); item != items_.end()) {
                found[id] = item->second;
            }
            return reply(200, found.dump());
        }
        return reply(404, "{}");
    }

    mutable std::mutex mutex_;
    std::vector<nlohmann::json> assets_;
    std::map<std::string, nlohmann::json> items_;
    /// Each game's manifest, and all that lies on the servers, by path.
    std::map<std::string, std::string> manifests_;
    std::map<std::string, std::string> cdn_;
    int damaged_{0};
    int chunksSent_{0};
    std::function<void()> ordered_;
    std::map<std::string, std::string> cloud_;
    std::filesystem::path cloudFolder_;
    std::set<std::string> access_;
    std::string refresh_;
    bool anySignIn_{false};
    int lasts_{28800};
    int granted_{0};
    int catalogAsked_{0};
    int failing_{0};
    /// Last, so no request outlives the rest.
    LoopbackServer server_;
};

} // namespace opensu::test
