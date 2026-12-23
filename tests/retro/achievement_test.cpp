// RetroAchievements end to end: opensu-retro with an account against a server of the test's own.
// The game's list is kept beside its saves with what the player had, one unlocks as the game's
// memory says so and reaches the server; without an account nothing is asked.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

#include "achievements/achievement_file.hpp"
#include "check.hpp"
#include "lucent/http.h"
#include "scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::achievements::Achievement;
using opensu::test::expect;

bool has(std::string_view text, std::string_view part) {
    return text.find(part) != std::string_view::npos;
}

/// RetroAchievements as far as a game needs it: one game of two achievements, the first unlocked
/// before, the second once the fake core's frame counter, in its save RAM, reaches 300: in
/// the second run, which goes on from the save of the first one's 240 frames.
class FakeServer {
  public:
    FakeServer()
        : server_{{}, [this](const lucent::http::Request& request) {
                      return answer(request);
                  }} {
        expect(server_.start(), "the test's server starts");
    }

    [[nodiscard]] std::string address() const {
        return "http://127.0.0.1:" + std::to_string(server_.port());
    }
    /// The bodies of the requests that came.
    [[nodiscard]] std::vector<std::string> asked() {
        const std::scoped_lock lock{mutex_};
        return asked_;
    }
    [[nodiscard]] std::string userAgent() {
        const std::scoped_lock lock{mutex_};
        return userAgent_;
    }

  private:
    lucent::http::Response answer(const lucent::http::Request& request) {
        {
            const std::scoped_lock lock{mutex_};
            asked_.push_back(request.body);
            userAgent_ = std::string{request.header("User-Agent").value_or("")};
        }
        const std::string_view form = request.body;
        lucent::http::Response response;
        response.content_type = "application/json";
        if (has(form, "r=login2")) {
            response.body = R"({"Success":true,"User":"Player","Token":"secret","Score":0})";
        } else if (has(form, "r=achievementsets")) {
            response.body = R"({"Success":true,"GameId":5,"Title":"Game","ConsoleId":7,
                "ImageIconUrl":"http://pictures/game.png","Sets":[{"AchievementSetId":1,"GameId":5,
                "Title":"","Type":"core","ImageIconUrl":"http://pictures/game.png",
                "Achievements":[
                {"ID":11,"Title":"Had","Description":"From before","Flags":3,"Points":5,
                 "MemAddr":"0xX006000=30","Author":"a","BadgeName":"1","Created":1,"Modified":1,
                 "BadgeURL":"http://pictures/1.png","BadgeLockedURL":"http://pictures/1_lock.png"},
                {"ID":12,"Title":"Now","Description":"300 frames","Flags":3,"Points":5,
                 "MemAddr":"0xX006000=300","Author":"a","BadgeName":"2","Created":1,"Modified":1,
                 "BadgeURL":"http://pictures/2.png","BadgeLockedURL":"http://pictures/2_lock.png"}
                ],"Leaderboards":[]}]})";
        } else if (has(form, "r=startsession")) {
            response.body = R"({"Success":true,"HardcoreUnlocks":[],
                "Unlocks":[{"ID":11,"When":1700000000}],"ServerNow":1700000100})";
        } else {
            response.body = R"({"Success":true,"Score":5,"SoftcoreScore":5,"AchievementID":12,
                "AchievementsRemaining":0})";
        }
        return response;
    }

    std::mutex mutex_;
    std::vector<std::string> asked_;
    std::string userAgent_;
    lucent::http::Server server_;
};

/// Runs the game for `frames` frames, as the player `user`, nobody when empty.
void play(const std::vector<std::string>& args, const std::string& server,
          const std::string& user) {
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (const std::string& arg : args) {
        argv.push_back(const_cast<char*>(arg.c_str()));
    }
    argv.push_back(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        setenv("OPENSU_ACHIEVEMENTS_SERVER", server.c_str(), 1);
        setenv("OPENSU_ACHIEVEMENTS_USER", user.c_str(), 1);
        setenv("OPENSU_ACHIEVEMENTS_TOKEN", user.empty() ? "" : "secret", 1);
        execv(argv[0], argv.data());
        _exit(127);
    }
    int status = 0;
    waitpid(child, &status, 0);
    expect(WIFEXITED(status) && WEXITSTATUS(status) == 0, "the game ends well");
}

} // namespace

int main(int argc, char** argv) try {
    expect(argc == 3, "usage: retro_achievement_test <opensu-retro> <fake core>");
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "retro-achievements"};
    const fs::path rom = scratch.path() / "game.nes";
    std::ofstream{rom, std::ios::binary} << std::string(64, 'x');
    const fs::path saves = scratch.path() / "saves";
    const fs::path kept = opensu::achievements::romAchievementsFile(saves, rom);
    const std::vector<std::string> args{argv[1],    "--core",   argv[2], "--saves",        saves,
                                        "--hidden", "--frames", "240",   "--achievements", "nes",
                                        rom};
    FakeServer server;

    play(args, server.address(), "");
    expect(server.asked().empty() && !fs::exists(kept), "without an account nothing is asked");

    play(args, server.address(), "Player");
    const std::vector<Achievement> list = opensu::achievements::readAchievements(kept);
    expect(list.size() == 2, "the game's two are kept");
    const Achievement& had = list[0].id == "11" ? list[0] : list[1];
    const Achievement& now = list[0].id == "11" ? list[1] : list[0];
    expect(had == Achievement{.id = "11",
                              .title = "Had",
                              .text = "From before",
                              .picture = "http://pictures/1.png",
                              .lockedPicture = "http://pictures/1_lock.png",
                              .unlocked = 1700000000},
           "the one from before with the time it was unlocked");
    expect(now.title == "Now" && now.unlocked && *now.unlocked > 1700000000,
           "the one the game reached is unlocked");
    int awards = 0;
    for (const std::string& body : server.asked()) {
        if (has(body, "r=awardachievement")) {
            ++awards;
            expect(has(body, "a=12") && has(body, "h=0"), "it is told in softcore");
        }
    }
    expect(awards == 1, "once");
    expect(server.userAgent().starts_with("openSU/") && has(server.userAgent(), "rcheevos/"),
           "openSU names itself to the server");
    std::puts("retro_achievement: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
