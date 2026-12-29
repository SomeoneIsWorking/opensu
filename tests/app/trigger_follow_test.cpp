// A trigger whose sensor weakens from one game to the next: it stays fully pulled without being
// calibrated again, and a game played with light pulls leaves it alone.
#include "app/trigger_follow.hpp"

#include <cstdio>
#include <filesystem>
#include <utility>
#include <vector>

#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace gamepad = opensu::gamepad;
using opensu::test::expect;

constexpr const char* key = "ally";
constexpr std::uint16_t rightTrigger = 5;

struct Rig {
    std::filesystem::path file;
    gamepad::PadCalibrations saved;
    gamepad::PullTally tally;
    opensu::app::TriggerFollow follow{make()};

    explicit Rig(std::filesystem::path kept) : file{std::move(kept)} {
        saved[key].axes[rightTrigger] = {0, 0, 160};
    }

    opensu::app::TriggerFollow make() {
        return {file,
                {.takePulls =
                     [this] {
                         return std::map<std::string, gamepad::TriggerPulls>{{key, tally.take()}};
                     },
                 .saved = [this]() -> const gamepad::PadCalibrations& {
                     return saved;
                 },
                 .keep =
                     [this](gamepad::PadCalibrations calibrations) {
                         saved = std::move(calibrations);
                     }}};
    }

    /// A game with sixty pulls that end between `least` and `most`, as the pad reports them.
    void play(int least, int most) {
        follow.service(true);
        gamepad::RawAxes raw;
        raw.range[rightTrigger] = {0, 255};
        for (int pull = 0; pull < 60; ++pull) {
            for (const int value : {0, least / 2, least + pull * (most - least) / 59, 60, 0}) {
                raw.value[rightTrigger] = value;
                tally.add(raw);
            }
        }
        follow.service(false);
    }
    [[nodiscard]] int pulled(int value) const {
        return gamepad::triggerValue(value, saved.at(key).axes.at(rightTrigger), {0, 255});
    }
};

void aWeakeningTriggerStaysFull(const std::filesystem::path& file) {
    Rig rig{file};
    rig.play(194, 212);
    rig.play(190, 208);
    expect(rig.pulled(160) == 255 && rig.pulled(140) < 255, "a sound trigger stays as calibrated");
    rig.play(126, 154);
    expect(rig.pulled(140) < 255, "one game says nothing yet");
    // openSU started again in between.
    rig.follow = rig.make();
    rig.play(122, 142);
    expect(rig.pulled(122) == 255, "two do: the weakest full pull is a full one");
    expect(rig.pulled(60) < 160, "and a half pull a half one");
    rig.play(200, 212);
    expect(rig.pulled(140) < 255, "it goes back up when the trigger reaches again");
    rig.saved.at(key).axes.at(rightTrigger).high = 100;
    rig.play(200, 212);
    rig.play(200, 212);
    expect(rig.saved.at(key).axes.at(rightTrigger).high == 100, "the player's calibration holds");
}

void lightPullsMoveNothing(const std::filesystem::path& file) {
    Rig rig{file};
    rig.play(190, 210);
    rig.play(60, 90);
    rig.play(190, 210);
    rig.play(60, 90);
    expect(rig.saved.at(key).axes.at(rightTrigger).high == 160, "a game of light pulls is ignored");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "trigger-follow"};
    std::filesystem::create_directories(scratch.path());
    aWeakeningTriggerStaysFull(scratch.path() / "weakening.json");
    lightPullsMoveNothing(scratch.path() / "light.json");
    std::printf("trigger_follow: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
