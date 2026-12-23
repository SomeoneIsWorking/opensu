#include "epic_achievements.hpp"

#include <fstream>
#include <map>
#include <stdexcept>
#include <utility>

#include <nlohmann/json.hpp>

#include "clock/iso_time.hpp"
#include "game.hpp"
#include "launch/command.hpp"

namespace opensu::library::epic {
namespace {

using achievements::Achievement;
using nlohmann::json;

constexpr std::string_view question =
    "query Achievements($account: String!, $sandbox: String!, $locale: String!) {"
    " Achievement { productAchievementsRecordBySandbox(sandboxId: $sandbox, locale: $locale) {"
    " achievements { achievement { name hidden unlockedDisplayName lockedDisplayName"
    " unlockedDescription lockedDescription unlockedIconLink lockedIconLink } } } }"
    " PlayerAchievement { playerAchievementGameRecordsBySandbox(epicAccountId: $account,"
    " sandboxId: $sandbox) { records { playerAchievements { playerAchievement {"
    " achievementName unlocked unlockDate } } } } } }";
/// Epic's store answers this path only to a client that names its launcher first.
constexpr std::string_view launcherName = "EpicGamesLauncher/14.0.8";
constexpr std::size_t maxAnswer = std::size_t{8} << 20U;

/// `value`'s text at `key`; empty when it has none.
std::string textOf(const json& value, const char* key) {
    const auto found = value.find(key);
    return found != value.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

/// The member at `path`, null when any step is missing or null.
json at(const json& value, std::initializer_list<const char*> path) {
    const json* here = &value;
    for (const char* step : path) {
        const auto next = here->is_object() ? here->find(step) : here->end();
        if (next == here->end()) {
            return nullptr;
        }
        here = &*next;
    }
    return *here;
}

/// When each unlocked achievement was unlocked, by name.
std::map<std::string, std::int64_t> unlocksOf(const json& records) {
    std::map<std::string, std::int64_t> unlocks;
    for (const json& record : records) {
        for (const json& entry : at(record, {"playerAchievements"})) {
            const json one = at(entry, {"playerAchievement"});
            if (one.is_object() && one.value("unlocked", false)) {
                unlocks.emplace(textOf(one, "achievementName"),
                                clock::parseIsoTime(textOf(one, "unlockDate")).value_or(0));
            }
        }
    }
    return unlocks;
}

std::string sandboxOf(const std::filesystem::path& legendaryConfig, const std::string& app) {
    std::ifstream in{legendaryConfig / "metadata" / (app + ".json")};
    const json known = in ? json::parse(in, nullptr, false) : json{};
    const json sandbox = at(known, {"metadata", "namespace"});
    if (!sandbox.is_string()) {
        throw std::runtime_error{"legendary knows no Epic game " + app};
    }
    return sandbox.get<std::string>();
}

struct Session {
    std::string account;
    std::string token;
};

Session sessionOf(const std::string& legendary) {
    const std::optional<launch::Captured> asked =
        launch::runCaptured(legendary, {"get-token", "--json", "--bearer"});
    const json granted =
        asked && asked->status == 0 ? json::parse(asked->output, nullptr, false) : json{};
    Session session;
    if (granted.is_object()) {
        session = {textOf(granted, "account_id"), textOf(granted, "access_token")};
    }
    if (session.account.empty() || session.token.empty()) {
        throw std::runtime_error{"legendary has no Epic session"};
    }
    return session;
}

} // namespace

std::vector<Achievement> readAchievements(std::string_view answer) {
    const json document = json::parse(answer, nullptr, false);
    const json data = at(document, {"data"});
    if (!data.is_object()) {
        throw std::runtime_error{"Epic's achievements answer has an unexpected shape"};
    }
    const std::map<std::string, std::int64_t> unlocks = unlocksOf(
        at(data, {"PlayerAchievement", "playerAchievementGameRecordsBySandbox", "records"}));
    std::vector<Achievement> list;
    for (const json& entry :
         at(data, {"Achievement", "productAchievementsRecordBySandbox", "achievements"})) {
        const json one = at(entry, {"achievement"});
        const std::string name = one.is_object() ? textOf(one, "name") : std::string{};
        if (name.empty()) {
            continue;
        }
        const auto unlocked = unlocks.find(name);
        const bool open = unlocked != unlocks.end();
        // A secret one's own words are its unlocked ones: the page covers them until it is shown.
        const bool secret = one.value("hidden", false);
        const bool own = open || secret;
        Achievement next{.id = name,
                         .title = textOf(one, own ? "unlockedDisplayName" : "lockedDisplayName"),
                         .text = textOf(one, own ? "unlockedDescription" : "lockedDescription"),
                         .secret = secret,
                         .picture = textOf(one, "unlockedIconLink"),
                         .lockedPicture = textOf(one, "lockedIconLink"),
                         .unlocked = {}};
        if (open) {
            next.unlocked = unlocked->second;
        }
        list.push_back(std::move(next));
    }
    return list;
}

std::vector<Achievement> askAchievements(const std::stop_token& stop, const net::WebClient& web,
                                         const AchievementHost& host, const std::string& app) {
    const std::string sandbox = sandboxOf(host.legendaryConfig, app);
    const Session session = sessionOf(host.legendary);
    const json body{
        {"query", question},
        {"variables", {{"account", session.account}, {"sandbox", sandbox}, {"locale", "en"}}}};
    const net::Result<net::WebClient::Answer> answer = web.request(
        stop, host.store,
        {"Content-Type: application/json", "Authorization: bearer " + session.token,
         "User-Agent: " + std::string{launcherName} + " " + host.client},
        net::WebClient::Guard{.maxBody = maxAnswer},
        net::WebClient::Sent{
            .method = "POST", .body = body.dump(), .user = {}, .password = {}, .follow = false});
    if (answer.stopped()) {
        throw RequestStopped{};
    }
    if (!answer) {
        throw std::runtime_error{"Epic cannot be reached (" + answer.error() + ")"};
    }
    if (answer->status != 200) {
        throw std::runtime_error{"Epic answered HTTP " + std::to_string(answer->status)};
    }
    return readAchievements(answer->body);
}

} // namespace opensu::library::epic
