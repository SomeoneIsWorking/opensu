#include "retro_achievements.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <stdexcept>
#include <unordered_set>
#include <utility>

#include <nlohmann/json.hpp>
#include <rc_api_runtime.h>
#include <rc_api_user.h>
#include <rc_hash.h>

#include "achievements/achievement_console.hpp"
#include "clock/iso_time.hpp"
#include "game.hpp"

namespace opensu::library::retro_achievements {
namespace {

using achievements::Achievement;
using nlohmann::json;

constexpr std::string_view ownServer = "https://retroachievements.org";
constexpr std::string_view ownPictures = "https://media.retroachievements.org";
/// Games from here on are ones a file is known for but does not play as listed.
constexpr std::uint32_t firstUnmatched = 1'000'000'000;
constexpr std::size_t maxAnswer = std::size_t{16} << 20U;

std::string text(const char* from) {
    return from != nullptr ? from : "";
}

std::string textOf(const json& value, const char* key) {
    const auto found = value.find(key);
    return found != value.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

/// The answer of any status to a request that a redirect may not carry elsewhere.
net::WebClient::Answer send(const std::stop_token& stop, const net::WebClient& web,
                            const Service& service, const std::string& url,
                            std::vector<std::string> headers, net::WebClient::Sent sent) {
    headers.push_back("User-Agent: " + service.client);
    sent.follow = false;
    net::Result<net::WebClient::Answer> answer =
        web.request(stop, url, headers, net::WebClient::Guard{.maxBody = maxAnswer}, sent);
    if (answer.stopped()) {
        throw RequestStopped{};
    }
    if (!answer) {
        throw std::runtime_error{"RetroAchievements can't be reached: " + answer.error()};
    }
    return std::move(*answer);
}

/// The web API's answer to `page`; `query` is sent after the key.
net::WebClient::Answer askWeb(const std::stop_token& stop, const net::WebClient& web,
                              const Service& service, const std::string& key, std::string_view page,
                              const std::string& query) {
    const std::string host = service.server.empty() ? std::string{ownServer} : service.server;
    return send(stop, web, service,
                host + "/API/" + std::string{page} + "?y=" + net::percentEncode(key) + query, {},
                {});
}

void refuseBadKey(long status) {
    if (status == 401 || status == 403) {
        throw std::runtime_error{"RetroAchievements refused the web API key."};
    }
}

/// One exchange of an rcheevos API: the request `make` fills in, its answer read by `read` into a
/// `Response` that `destroy` frees.
template <typename Response, auto Read, auto Destroy> class Exchange {
  public:
    template <typename Make>
    Exchange(const std::stop_token& stop, const net::WebClient& web, const Service& service,
             Make make) {
        const rc_api_host_t host{.host = service.server.c_str(), .media_host = nullptr};
        rc_api_request_t request{};
        const int made = make(&request, service.server.empty() ? nullptr : &host);
        const std::string url = text(request.url);
        const std::string type = text(request.content_type);
        net::WebClient::Sent sent{};
        if (request.post_data != nullptr) {
            sent.method = "POST";
            sent.body = request.post_data;
        }
        rc_api_destroy_request(&request);
        if (made != RC_OK) {
            throw std::runtime_error{"RetroAchievements' request cannot be made"};
        }
        const net::WebClient::Answer answer =
            send(stop, web, service, url,
                 type.empty() ? std::vector<std::string>{}
                              : std::vector<std::string>{"Content-Type: " + type},
                 std::move(sent));
        const rc_api_server_response_t came{.body = answer.body.data(),
                                            .body_length = answer.body.size(),
                                            .http_status_code = static_cast<int>(answer.status)};
        const int read = Read(&response_, &came);
        if (read != RC_OK || response_.response.succeeded == 0) {
            const std::string why = text(response_.response.error_message);
            Destroy(&response_);
            throw std::runtime_error{"RetroAchievements answered HTTP " +
                                     std::to_string(answer.status) +
                                     (why.empty() ? "" : ": " + why)};
        }
    }
    ~Exchange() {
        Destroy(&response_);
    }
    Exchange(const Exchange&) = delete;
    Exchange& operator=(const Exchange&) = delete;
    Exchange(Exchange&&) = delete;
    Exchange& operator=(Exchange&&) = delete;

    [[nodiscard]] const Response& operator*() const noexcept {
        return response_;
    }

  private:
    Response response_{};
};

using HashAnswer =
    Exchange<rc_api_resolve_hash_response_t, rc_api_process_resolve_hash_server_response,
             rc_api_destroy_resolve_hash_response>;
using SetsAnswer =
    Exchange<rc_api_fetch_game_sets_response_t, rc_api_process_fetch_game_sets_server_response,
             rc_api_destroy_fetch_game_sets_response>;
using UnlocksAnswer = Exchange<rc_api_fetch_user_unlocks_response_t,
                               rc_api_process_fetch_user_unlocks_server_response,
                               rc_api_destroy_fetch_user_unlocks_response>;

/// The hash RetroAchievements knows `rom` by; empty when the file is not one of `console`'s.
std::string hashOf(std::uint32_t console, const std::filesystem::path& rom) {
    const std::string path = rom.string();
    rc_hash_iterator_t files{};
    rc_hash_initialize_iterator(&files, path.c_str(), nullptr, 0);
    std::array<char, 33> hash{};
    const int made = rc_hash_generate(hash.data(), console, &files);
    rc_hash_destroy_iterator(&files);
    return made != 0 ? hash.data() : std::string{};
}

/// Its number for the game whose file hashes to `hash`, which needs no account; 0 for none.
std::uint32_t gameOf(const std::stop_token& stop, const net::WebClient& web, const Service& service,
                     const std::string& hash) {
    const rc_api_resolve_hash_request_t wanted{
        .username = nullptr, .api_token = nullptr, .game_hash = hash.c_str()};
    const HashAnswer answer{
        stop, web, service, [&wanted](rc_api_request_t* request, const rc_api_host_t* host) {
            return rc_api_init_resolve_hash_request_hosted(request, &wanted, host);
        }};
    return (*answer).game_id;
}

std::vector<Achievement> askWithToken(const std::stop_token& stop, const net::WebClient& web,
                                      const Service& service, const Login& login,
                                      std::uint32_t game) {
    const rc_api_fetch_game_sets_request_t setsWanted{.username = login.user.c_str(),
                                                      .api_token = login.secret.c_str(),
                                                      .game_id = game,
                                                      .game_hash = nullptr};
    const SetsAnswer sets{
        stop, web, service, [&setsWanted](rc_api_request_t* request, const rc_api_host_t* host) {
            return rc_api_init_fetch_game_sets_request_hosted(request, &setsWanted, host);
        }};
    // Softcore's, which hold hardcore's too.
    const rc_api_fetch_user_unlocks_request_t unlocksWanted{.username = login.user.c_str(),
                                                            .api_token = login.secret.c_str(),
                                                            .game_id = game,
                                                            .hardcore = 0};
    const UnlocksAnswer unlocks{
        stop, web, service, [&unlocksWanted](rc_api_request_t* request, const rc_api_host_t* host) {
            return rc_api_init_fetch_user_unlocks_request_hosted(request, &unlocksWanted, host);
        }};
    const std::span ids{(*unlocks).achievement_ids, (*unlocks).num_achievement_ids};
    const std::unordered_set<std::uint32_t> open{ids.begin(), ids.end()};
    std::vector<Achievement> list;
    for (const rc_api_achievement_set_definition_t& set :
         std::span{(*sets).sets, (*sets).num_sets}) {
        for (const rc_api_achievement_definition_t& one :
             std::span{set.achievements, set.num_achievements}) {
            if (one.category != RC_ACHIEVEMENT_CATEGORY_CORE) {
                continue;
            }
            list.push_back(Achievement{
                .id = std::to_string(one.id),
                .title = text(one.title),
                .text = text(one.description),
                .picture = text(one.badge_url),
                .lockedPicture = text(one.badge_locked_url),
                .unlocked = open.contains(one.id) ? std::optional<std::int64_t>{0} : std::nullopt});
        }
    }
    return list;
}

} // namespace

std::vector<Achievement> readProgress(std::string_view answer, const Service& service) {
    const json document = json::parse(answer, nullptr, false);
    if (document.is_array() && document.empty()) {
        throw std::runtime_error{"RetroAchievements knows no such player or game"};
    }
    const auto entries =
        document.is_object() ? document.find("Achievements") : json::const_iterator{};
    if (!document.is_object() || entries == document.end()) {
        throw std::runtime_error{"RetroAchievements' answer has an unexpected shape"};
    }
    const std::string pictures =
        (service.server.empty() ? std::string{ownPictures} : service.server) + "/Badge/";
    std::vector<std::pair<std::int64_t, Achievement>> ordered;
    for (const auto& [id, one] : entries->items()) {
        if (!one.is_object()) {
            continue;
        }
        const std::string badge = textOf(one, "BadgeName");
        Achievement next{.id = id,
                         .title = textOf(one, "Title"),
                         .text = textOf(one, "Description"),
                         .picture = badge.empty() ? "" : pictures + badge + ".png",
                         .lockedPicture = badge.empty() ? "" : pictures + badge + "_lock.png",
                         .unlocked = {}};
        const std::string earned = textOf(one, "DateEarned");
        if (!earned.empty()) {
            next.unlocked = clock::parseIsoTime(earned).value_or(0);
        }
        const auto order = one.find("DisplayOrder");
        ordered.emplace_back(
            order != one.end() && order->is_number_integer() ? order->get<std::int64_t>() : 0,
            std::move(next));
    }
    std::ranges::stable_sort(ordered, {}, &std::pair<std::int64_t, Achievement>::first);
    std::vector<Achievement> list;
    list.reserve(ordered.size());
    for (auto& [order, one] : ordered) {
        list.push_back(std::move(one));
    }
    return list;
}

std::string askName(const std::stop_token& stop, const net::WebClient& web, const Service& service,
                    const std::string& user, const std::string& key) {
    const net::WebClient::Answer answer =
        askWeb(stop, web, service, key, "API_GetUserProfile.php", "&u=" + net::percentEncode(user));
    refuseBadKey(answer.status);
    if (answer.status == 404 || answer.status == 422) {
        throw std::runtime_error{"RetroAchievements has no account named " + user + "."};
    }
    const json profile = json::parse(answer.body, nullptr, false);
    const std::string name = profile.is_object() ? textOf(profile, "User") : std::string{};
    if (answer.status != 200 || name.empty()) {
        throw std::runtime_error{"RetroAchievements answered HTTP " +
                                 std::to_string(answer.status) + "."};
    }
    return name;
}

std::vector<Achievement> askAchievements(const std::stop_token& stop, const net::WebClient& web,
                                         const Service& service, const Login& login,
                                         std::string_view system,
                                         const std::filesystem::path& rom) {
    const std::optional<std::uint32_t> console = achievements::achievementConsole(system);
    const std::string hash = console ? hashOf(*console, rom) : std::string{};
    const std::uint32_t game = hash.empty() ? 0 : gameOf(stop, web, service, hash);
    if (game == 0 || game >= firstUnmatched) {
        return {};
    }
    if (login.kind == Login::Kind::Token) {
        return askWithToken(stop, web, service, login, game);
    }
    const net::WebClient::Answer answer =
        askWeb(stop, web, service, login.secret, "API_GetGameInfoAndUserProgress.php",
               "&g=" + std::to_string(game) + "&u=" + net::percentEncode(login.user));
    refuseBadKey(answer.status);
    if (answer.status != 200) {
        throw std::runtime_error{"RetroAchievements answered HTTP " +
                                 std::to_string(answer.status)};
    }
    return readProgress(answer.body, service);
}

} // namespace opensu::library::retro_achievements
