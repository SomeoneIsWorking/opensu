#include "achievement_client.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

#include <rc_consoles.h>

#include "achievements/achievement_file.hpp"
#include "lucent/log.h"

namespace opensu::retro {
namespace {

/// How long the end of a game waits for its last unlocks to reach the server.
constexpr std::chrono::milliseconds lastWait{3000};

/// The one rcheevos adds to a list to warn of a client the server does not know, which matters to
/// hardcore alone.
constexpr std::uint32_t warningId = 101000001;

struct SystemConsole {
    std::string_view system;
    std::uint32_t console;
};

constexpr std::array consoles{
    SystemConsole{"nes", RC_CONSOLE_NINTENDO},
    SystemConsole{"snes", RC_CONSOLE_SUPER_NINTENDO},
    SystemConsole{"gb", RC_CONSOLE_GAMEBOY},
    SystemConsole{"gbc", RC_CONSOLE_GAMEBOY_COLOR},
    SystemConsole{"gba", RC_CONSOLE_GAMEBOY_ADVANCE},
    SystemConsole{"n64", RC_CONSOLE_NINTENDO_64},
    SystemConsole{"nds", RC_CONSOLE_NINTENDO_DS},
    SystemConsole{"n3ds", RC_CONSOLE_NINTENDO_3DS},
    SystemConsole{"gc", RC_CONSOLE_GAMECUBE},
    SystemConsole{"wii", RC_CONSOLE_WII},
    SystemConsole{"psx", RC_CONSOLE_PLAYSTATION},
    SystemConsole{"ps2", RC_CONSOLE_PLAYSTATION_2},
    SystemConsole{"psp", RC_CONSOLE_PSP},
    SystemConsole{"dreamcast", RC_CONSOLE_DREAMCAST},
    SystemConsole{"arcade", RC_CONSOLE_ARCADE},
};

std::string text(const char* from) {
    return from != nullptr ? from : "";
}

std::string pictureOf(const rc_client_achievement_t& achievement, int state) {
    std::array<char, 512> url{};
    const int result =
        rc_client_achievement_get_image_url(&achievement, state, url.data(), url.size());
    return result == RC_OK ? url.data() : "";
}

/// rcheevos' own part of the user agent.
std::string rcheevosClause() {
    std::array<char, 64> clause{};
    rc_client_get_user_agent_clause(nullptr, clause.data(), clause.size());
    return clause.data();
}

/// The loaded core's memory `id`, as rcheevos asks for it.
void RC_CCONV coreMemory(std::uint32_t id, rc_libretro_core_memory_info_t* info) {
    const std::span<std::byte> memory = Core::memoryOfLoaded(id);
    info->data = reinterpret_cast<std::uint8_t*>(memory.data());
    info->size = memory.size();
}

AchievementClient& ownerOf(const rc_client_t* client) {
    return *static_cast<AchievementClient*>(rc_client_get_userdata(client));
}

} // namespace

std::optional<std::uint32_t> achievementConsole(std::string_view system) {
    const auto* const found = std::ranges::find(consoles, system, &SystemConsole::system);
    return found == consoles.end() ? std::nullopt : std::optional{found->console};
}

AchievementClient::AchievementClient(const Account& account, Game game, const Service& service,
                                     Core& core, const CoreEnvironment& environment)
    : core_{core}, environment_{environment}, game_{std::move(game)},
      server_{service.userAgent + " " + rcheevosClause()},
      client_{rc_client_create(readMemory, call)} {
    rc_client_set_userdata(client_.get(), this);
    rc_client_set_event_handler(client_.get(), heard);
    rc_client_enable_logging(client_.get(), RC_CLIENT_LOG_LEVEL_WARN,
                             [](const char* message, const rc_client_t* /*client*/) {
                                 lucent::warn("achievements", "{}", message);
                             });
    rc_client_set_hardcore_enabled(client_.get(), 0);
    // The core's memory is read between its frames only.
    rc_client_set_allow_background_memory_reads(client_.get(), 0);
    if (!service.host.empty()) {
        rc_client_set_host(client_.get(), service.host.c_str());
    }
    rc_client_begin_login_with_token(client_.get(), account.user.c_str(), account.token.c_str(),
                                     signedIn, nullptr);
    rc_client_begin_identify_and_load_game(client_.get(), game_.console, game_.rom.string().c_str(),
                                           nullptr, 0, loaded, nullptr);
}

AchievementClient::~AchievementClient() {
    server_.finish(lastWait);
    client_.reset();
    if (memory_) {
        rc_libretro_memory_destroy(&*memory_);
    }
}

void AchievementClient::ran() {
    server_.deliver();
    rc_client_do_frame(client_.get());
}

void AchievementClient::held() {
    server_.deliver();
    rc_client_idle(client_.get());
}

void AchievementClient::moved() {
    rc_client_reset(client_.get());
}

std::uint32_t AchievementClient::read(std::uint32_t address, std::uint8_t* buffer,
                                      std::uint32_t count) {
    if (!memory_) {
        memory_.emplace();
        const std::optional<retro_memory_map> map = environment_.memoryMap();
        rc_libretro_memory_init(&*memory_, map ? &*map : nullptr, coreMemory, game_.console);
        if (memory_->total_size == 0) {
            lucent::warn("achievements",
                         "{} shows none of the console's memory: nothing can be "
                         "unlocked",
                         core_.name());
        }
    }
    return rc_libretro_memory_read(&*memory_, address, buffer, count);
}

std::uint32_t AchievementClient::readMemory(std::uint32_t address, std::uint8_t* buffer,
                                            std::uint32_t count, rc_client_t* client) {
    return ownerOf(client).read(address, buffer, count);
}

void AchievementClient::call(const rc_api_request_t* request, rc_client_server_callback_t callback,
                             void* data, rc_client_t* client) {
    ownerOf(client).server_.ask(request->url, text(request->post_data), text(request->content_type),
                                [callback, data](const AchievementServer::Answer& answer) {
                                    const rc_api_server_response_t response{
                                        .body = answer.body.data(),
                                        .body_length = answer.body.size(),
                                        .http_status_code =
                                            answer.status != 0
                                                ? static_cast<int>(answer.status)
                                                : RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR};
                                    callback(&response, data);
                                });
}

void AchievementClient::signedIn(int result, const char* error, rc_client_t* /*client*/,
                                 void* /*data*/) {
    if (result != RC_OK) {
        lucent::warn("achievements", "RetroAchievements did not take the sign-in: {}", text(error));
    }
}

void AchievementClient::loaded(int result, const char* error, rc_client_t* client, void* /*data*/) {
    if (result != RC_OK) {
        lucent::info("achievements", "no achievements for this game: {}", text(error));
        return;
    }
    const rc_client_game_t* game = rc_client_get_game_info(client);
    rc_client_user_game_summary_t summary{};
    rc_client_get_user_game_summary(client, &summary);
    lucent::info("achievements", "{}: {} of {} unlocked", text(game->title),
                 summary.num_unlocked_achievements, summary.num_core_achievements);
    ownerOf(client).keep();
}

void AchievementClient::heard(const rc_client_event_t* event, rc_client_t* client) {
    switch (event->type) {
    case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED:
        if (event->achievement->id != warningId) {
            lucent::info("achievements", "unlocked {}", text(event->achievement->title));
            ownerOf(client).keep();
        }
        break;
    case RC_CLIENT_EVENT_SERVER_ERROR:
        lucent::warn("achievements", "RetroAchievements refused {}: {}",
                     text(event->server_error->api), text(event->server_error->error_message));
        break;
    default:
        break;
    }
}

void AchievementClient::keep() {
    const std::unique_ptr<rc_client_achievement_list_t,
                          decltype(&rc_client_destroy_achievement_list)>
        found{rc_client_create_achievement_list(client_.get(), RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE,
                                                RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE),
              rc_client_destroy_achievement_list};
    std::vector<achievements::Achievement> list;
    for (std::uint32_t at = 0; at < found->num_buckets; ++at) {
        const rc_client_achievement_bucket_t& bucket = found->buckets[at];
        for (std::uint32_t one = 0; one < bucket.num_achievements; ++one) {
            const rc_client_achievement_t& each = *bucket.achievements[one];
            if (each.id == warningId) {
                continue;
            }
            const bool unlocked = each.unlocked != RC_CLIENT_ACHIEVEMENT_UNLOCKED_NONE;
            list.push_back(achievements::Achievement{
                .id = std::to_string(each.id),
                .title = text(each.title),
                .text = text(each.description),
                .picture = pictureOf(each, RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED),
                .lockedPicture = pictureOf(each, RC_CLIENT_ACHIEVEMENT_STATE_ACTIVE),
                .unlocked =
                    unlocked ? std::optional<std::int64_t>{each.unlock_time} : std::nullopt});
        }
    }
    std::string error;
    if (!achievements::writeAchievements(game_.file, list, error)) {
        lucent::error("achievements", "cannot keep the list: {}", error);
    }
}

} // namespace opensu::retro
