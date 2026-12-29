#include "achievements.hpp"

#include <initializer_list>
#include <map>
#include <stdexcept>
#include <utility>

#include <nlohmann/json.hpp>

#include "clock/iso_time.hpp"

namespace opensu::epic {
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

std::vector<Achievement> askAchievements(const std::stop_token& stop, const Hosts& hosts,
                                         const net::WebClient& web, const Session& session,
                                         const std::string& space) {
    const std::string signIn = session.header(stop);
    const json body{
        {"query", question},
        {"variables", {{"account", session.player().id}, {"sandbox", space}, {"locale", "en"}}}};
    const net::Result<net::WebClient::Answer> answer = web.request(
        stop, hosts.store + "/graphql",
        {"Content-Type: application/json", signIn,
         "User-Agent: " + std::string{launcherName} + " openSU-epic/" OPENSU_EPIC_VERSION},
        {.maxBody = maxAnswer},
        {.method = "POST", .body = body.dump(), .user = {}, .password = {}, .follow = false});
    if (answer.stopped()) {
        throw Stopped{};
    }
    if (!answer) {
        throw std::runtime_error{"Epic did not answer (" + answer.error() + ")."};
    }
    if (answer->status != 200) {
        throw std::runtime_error{"Epic did not answer (HTTP " + std::to_string(answer->status) +
                                 ")."};
    }
    return readAchievements(answer->body);
}

} // namespace opensu::epic
