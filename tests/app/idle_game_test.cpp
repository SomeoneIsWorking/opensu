// A game played on this device that nobody touches: asked about a minute before its time is over,
// going on after a press or while a guest plays, suspended when nobody answers.
#include "idle_game.hpp"

#include <chrono>
#include <string>
#include <vector>

#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;
using namespace std::chrono_literals;

struct Rig {
    /// The game as it stands `after` the start, touched or not.
    void at(std::chrono::seconds after, bool touched = false) {
        idle.follow({.gameId = game,
                     .title = "Zuma Deluxe",
                     .limit = limit,
                     .touched = touched,
                     .guest = guest},
                    start + after);
        ui.frame(1.0);
    }
    [[nodiscard]] bool asks() const {
        return ui.navigator.active();
    }

    test::InterfaceRig ui;
    audio::SdlSoundPlayer sounds;
    std::string game{"steam:3330"};
    std::chrono::minutes limit{10};
    std::optional<app::IdleGame::Clock::time_point> guest;
    std::vector<std::string> suspended;
    app::IdleGame idle{ui.navigator, sounds, [this](const std::string& id) {
                           suspended.push_back(id);
                           return true;
                       }};
    app::IdleGame::Clock::time_point start{1h};
};

void nobodyAnswers() {
    Rig rig;
    rig.at(0s);
    rig.at(8min);
    expect(!rig.asks(), "nothing covers a game a minute too early");
    rig.at(9min);
    expect(rig.asks() && rig.suspended.empty(), "asked a minute before");
    rig.at(10min);
    expect(!rig.asks() && rig.suspended == std::vector<std::string>{"steam:3330"},
           "suspended when nobody answers");
}

void aPressKeepsItGoing() {
    Rig rig;
    rig.at(0s);
    rig.at(9min + 30s);
    rig.at(9min + 40s, true);
    expect(!rig.asks(), "a press answers the question");
    rig.at(11min);
    expect(rig.suspended.empty(), "and the game goes on");
}

void aGuestStillPlays() {
    Rig rig;
    rig.at(0s);
    rig.guest = rig.start + 9min;
    rig.at(10min);
    expect(!rig.asks() && rig.suspended.empty(), "one player who plays keeps it going for all");
}

void leftOff() {
    Rig rig;
    rig.limit = 0min;
    rig.at(0s);
    rig.at(600min);
    expect(!rig.asks() && rig.suspended.empty(), "off suspends nothing");
}

} // namespace

int main() try {
    nobodyAnswers();
    aPressKeepsItGoing();
    aGuestStillPlays();
    leftOff();
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
