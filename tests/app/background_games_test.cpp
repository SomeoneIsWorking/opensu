// What the games behind the one in front do, by the setting and by what kind of game each is, and
// the level each plays at.
#include <map>
#include <string>
#include <vector>

#include "background_games.hpp"
#include "launch/group_freeze.hpp"
#include "settings/sound_settings.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using opensu::test::expect;

struct Rig {
    settings::LayerKeys rom{.game = "rom:a", .system = "gba", .emulator = "mgba"};
    settings::LayerKeys store{.game = "steam:1", .system = {}, .emulator = {}};
    settings::SettingLayers layers;
    std::map<std::string, bool> frozen;
    std::vector<float> levels;
    app::BackgroundGames::Clock::time_point clock{std::chrono::hours{1}};
    app::BackgroundGames games{
        layers, app::BackgroundGames::Hooks{
                    .owns =
                        [](const std::string&, launch::ProcessId) {
                            return true;
                        },
                    .freeze =
                        [this](const std::string& id, bool on) {
                            frozen[id] = on;
                            return true;
                        },
                    .play =
                        [this](const std::vector<app::BackgroundGames::Level>& games) {
                            levels.clear();
                            for (const app::BackgroundGames::Level& game : games) {
                                levels.push_back(game.level);
                            }
                        }}};

    void look(const std::string& front, bool guests = false) {
        clock += std::chrono::seconds{2};
        games.follow({.games = {{.id = "rom:a", .keys = rom}, {.id = "steam:1", .keys = store}},
                      .front = front,
                      .guests = guests},
                     clock);
    }
};

void theOneBehindRests() {
    Rig rig;
    rig.look("steam:1");
    expect(rig.games.paused("rom:a") && rig.frozen["rom:a"], "a ROM game behind pauses");
    expect(rig.levels == std::vector<float>{0.0f, 1.0f}, "and the one in front is heard");
    rig.look("rom:a");
    expect(!rig.games.paused("rom:a") && !rig.frozen["rom:a"], "it plays on once in front");
    expect(!rig.games.paused("steam:1") && rig.levels == std::vector<float>{1.0f, 0.0f},
           "a store game behind only falls silent");
    rig.look("steam:1", true);
    expect(!rig.games.paused("rom:a") && rig.levels == std::vector<float>{1.0f, 1.0f},
           "with a guest here every game keeps playing");
}

void aSuspendedGameIsOnlySilenced() {
    Rig rig;
    rig.layers.set({settings::Layer::Kind::Game, "rom:a"}, settings::behindKey, "plays");
    rig.games.follow({.games = {{.id = "rom:a", .keys = rig.rom, .suspended = true}},
                      .front = {},
                      .guests = false},
                     rig.clock);
    expect(rig.levels == std::vector<float>{0.0f}, "a suspended game is not heard");
    expect(rig.frozen.empty(), "and whoever suspended it lets it go again");
}

void theSettingWins() {
    Rig rig;
    rig.layers.set({settings::Layer::Kind::Game, "rom:a"}, settings::behindKey, "plays");
    rig.layers.set({settings::Layer::Kind::Game, "rom:a"}, settings::volumeKey, "50");
    rig.layers.set({settings::Layer::Kind::Game, "steam:1"}, settings::behindKey, "paused");
    rig.look("steam:1");
    expect(!rig.games.paused("rom:a") && rig.levels == std::vector<float>{0.125f, 1.0f},
           "a game kept playing plays at its volume");
    rig.look("rom:a");
    expect(rig.games.paused("steam:1"), "a store game pauses where the player says so");
}

void findsTheScope() {
    expect(launch::freezeFile("0::/user.slice/app.slice/opensu-game-1.scope/inner\n",
                              "opensu-game-1.scope", "/sys/fs/cgroup") ==
               "/sys/fs/cgroup/user.slice/app.slice/opensu-game-1.scope/cgroup.freeze",
           "a process deeper in the scope finds the scope's file");
    expect(launch::freezeFile("0::/user.slice/other.scope\n", "opensu-game-1.scope", "/x").empty(),
           "a process of another scope finds none");
    expect(launch::freezeFile("0::/user.slice\n", "", "/x").empty(), "nor does a game of no scope");
}

} // namespace

int main() try {
    theOneBehindRests();
    theSettingWins();
    aSuspendedGameIsOnlySilenced();
    findsTheScope();
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
