// The resolution of the screen openSU shows on: kept for that screen alone, given to it again when
// it shows, and taken back when the player, who may see nothing, does not answer.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "screen_resolution.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using namespace std::chrono_literals;
using gpu2d::ui::Action;
using host::ScreenMode;
using test::expect;

constexpr ScreenMode large{3840, 2160, 30};
constexpr ScreenMode fast{1920, 1080, 60};
constexpr ScreenMode panel{1920, 1080, 120};

class OutputScreens final : public host::Screens {
  public:
    std::optional<std::vector<host::Screen>> read() override {
        return std::nullopt;
    }
    std::string use(const std::string& /*id*/) override {
        return {};
    }
    std::vector<ScreenMode> modes() override {
        return offered;
    }
    std::string setMode(const std::optional<ScreenMode>& mode) override {
        asked.push_back(mode);
        return {};
    }

    std::vector<ScreenMode> offered{large, fast};
    std::vector<std::optional<ScreenMode>> asked;
};

struct Rig {
    void press(Action action) {
        ui.navigator.act(action);
        ui.frame(1.0);
    }

    /// What the row reads; empty without one.
    [[nodiscard]] std::string shown() const {
        const std::optional<opensu::ui::SettingsRow> row = resolution.row("r");
        return row ? row->value : std::string{};
    }

    test::InterfaceRig ui;
    app::Preferences preferences{settings::Store{std::filesystem::path{OPENSU_TEST_SCRATCH} /
                                                 "screen_resolution" / "settings.json"},
                                 [](const std::string&) {
                                 }};
    OutputScreens screens;
    app::ScreenResolution resolution{&screens, preferences, ui.navigator, [](const std::string&) {
                                     }};
    app::ScreenResolution::Clock::time_point now{app::ScreenResolution::Clock::now()};
    const app::SizedScreen tv{.identity = "GSM:1:1", .name = "TV"};
    const app::SizedScreen own{.identity = "BOE:2:2", .name = "Built-in screen"};
};

void aScreenKeepsItsOwnResolution() {
    Rig rig;
    rig.resolution.shownOn(rig.tv);
    expect(rig.screens.asked.empty() && rig.shown() == "Automatic",
           "a screen with none set is left at its own");
    rig.resolution.choose(1, rig.now);
    rig.ui.frame(1.0);
    expect(rig.screens.asked.back() == large && rig.preferences.values().screenModes.empty(),
           "a picked one is shown and not kept yet");
    rig.press(Action::Accept);
    rig.resolution.tick(rig.now + 1min);
    expect(rig.screens.asked.size() == 1 && rig.shown() == "3840 x 2160 at 30 Hz", "Keep keeps it");
    rig.screens.offered = {panel};
    rig.resolution.shownOn(rig.own);
    expect(rig.screens.asked.size() == 1 && rig.shown() == "Automatic",
           "the built-in screen does not take the TV's");
    rig.screens.offered = {large, fast};
    rig.resolution.shownOn(rig.tv);
    expect(rig.screens.asked.size() == 2 && rig.screens.asked.back() == large,
           "back on the TV it is given again");
    rig.screens.offered = {fast};
    rig.resolution.shownOn(rig.tv);
    expect(rig.screens.asked.size() == 2 && rig.shown() == "Automatic",
           "a cable that cannot carry it is not asked to");
}

void anUnansweredOneIsTakenBack() {
    Rig rig;
    rig.resolution.shownOn(rig.tv);
    rig.resolution.choose(1, rig.now);
    rig.ui.frame(1.0);
    rig.resolution.tick(rig.now + 5s);
    expect(rig.screens.asked.size() == 1, "it waits for the answer");
    rig.resolution.tick(rig.now + 16s);
    rig.ui.frame(1.0);
    expect(rig.screens.asked.size() == 2 && !rig.screens.asked.back() &&
               !rig.ui.navigator.active() && rig.preferences.values().screenModes.empty(),
           "with none the old one is back, the question gone and nothing kept");
    rig.resolution.choose(2, rig.now);
    rig.ui.frame(1.0);
    rig.press(Action::Back);
    expect(rig.screens.asked.size() == 4 && !rig.screens.asked.back(), "Back takes it back too");
}

} // namespace

int main() try {
    std::filesystem::remove_all(std::filesystem::path{OPENSU_TEST_SCRATCH} / "screen_resolution");
    anUnansweredOneIsTakenBack();
    aScreenKeepsItsOwnResolution();
    std::printf("screen_resolution: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
