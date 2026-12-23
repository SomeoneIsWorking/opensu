// achievement_client — RetroAchievements for the game being played: rcheevos' client signed in to
// the player's account, reading the console's memory after each frame, its list and unlocks kept
// in the game's file for the shell. In softcore, as openSU loads states. All of it on the frame
// loop but the requests.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <rc_client.h>
#include <rc_libretro.h>

#include "achievement_server.hpp"
#include "core.hpp"
#include "core_environment.hpp"

namespace opensu::retro {

/// RetroAchievements' number for the console of the ES-DE system `system`; nothing for one it has
/// no games for.
[[nodiscard]] std::optional<std::uint32_t> achievementConsole(std::string_view system);

class AchievementClient {
  public:
    struct Account {
        std::string user;
        /// What the sign-in gave in place of the password.
        std::string token;
    };
    struct Game {
        std::uint32_t console{0};
        std::filesystem::path rom;
        /// Where its list is kept (`achievements::romAchievementsFile`).
        std::filesystem::path file;
    };
    /// Where RetroAchievements is: its own server when `host` is empty.
    struct Service {
        std::string userAgent;
        std::string host{};
    };

    /// Signs in and asks for the game's list; `core` has the game loaded and outlives this.
    AchievementClient(const Account& account, Game game, const Service& service, Core& core,
                      const CoreEnvironment& environment);
    /// Waits a moment for unlocks still on their way to the server.
    ~AchievementClient();
    AchievementClient(const AchievementClient&) = delete;
    AchievementClient& operator=(const AchievementClient&) = delete;
    AchievementClient(AchievementClient&&) = delete;
    AchievementClient& operator=(AchievementClient&&) = delete;

    /// The core ran a frame.
    void ran();
    /// The loop went round with the game held.
    void held();
    /// The game went to another moment, by a state or a reset: nothing under way counts.
    void moved();

  private:
    struct Closer {
        void operator()(rc_client_t* client) const noexcept {
            rc_client_destroy(client);
        }
    };

    static std::uint32_t RC_CCONV readMemory(std::uint32_t address, std::uint8_t* buffer,
                                             std::uint32_t count, rc_client_t* client);
    static void RC_CCONV call(const rc_api_request_t* request, rc_client_server_callback_t callback,
                              void* data, rc_client_t* client);
    static void RC_CCONV heard(const rc_client_event_t* event, rc_client_t* client);
    static void RC_CCONV signedIn(int result, const char* error, rc_client_t* client, void* data);
    static void RC_CCONV loaded(int result, const char* error, rc_client_t* client, void* data);

    [[nodiscard]] std::uint32_t read(std::uint32_t address, std::uint8_t* buffer,
                                     std::uint32_t count);
    /// Writes the list with what is unlocked.
    void keep();

    Core& core_;
    const CoreEnvironment& environment_;
    Game game_;
    AchievementServer server_;
    /// The console's memory as RetroAchievements numbers it, found at the first read.
    std::optional<rc_libretro_memory_regions_t> memory_;
    std::unique_ptr<rc_client_t, Closer> client_;
};

} // namespace opensu::retro
