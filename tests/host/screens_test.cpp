// The screens through a fake kscreen-doctor.
#include "host/screens.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
using opensu::host::Runner;
using opensu::host::Screen;
using opensu::launch::Captured;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

// The Ally docked to a TV, the TV on and the panel off.
constexpr const char* docked = R"({"outputs": [
  {"id": 1, "name": "DP-2", "type": 14, "connected": true, "enabled": true, "priority": 1,
   "currentModeId": "12", "modes": [{"id": "1", "refreshRate": 30, "size": {"width": 3840, "height": 2160}},
   {"id": "12", "refreshRate": 60.0, "size": {"width": 1920, "height": 1080}}]},
  {"id": 2, "name": "eDP-1", "type": 7, "connected": true, "enabled": false, "priority": 1,
   "currentModeId": "53", "modes": [{"id": "53", "refreshRate": 119.999, "size": {"width": 1920, "height": 1080}}]},
  {"id": 3, "name": "HDMI-A-1", "type": 12, "connected": false, "enabled": false, "priority": 0,
   "currentModeId": "", "modes": []}
]})";

void theAnswerIsRead() {
    const auto screens = opensu::host::screensOf(docked);
    expect(screens && screens->size() == 2, "the connected screens");
    expect(screens.value()[0] ==
               Screen{"eDP-1", "Built-in screen", "1920x1080 at 120 Hz", false, true},
           "the built-in one first, off");
    expect(screens.value()[1] == Screen{"DP-2", "DisplayPort (DP-2)", "1920x1080 at 60 Hz", true},
           "the TV in use, in the mode it is in");
    expect(!opensu::host::screensOf("not json") && !opensu::host::screensOf("{}"),
           "anything else is no answer");
}

void usingAScreenTurnsTheOthersOff() {
    std::vector<std::vector<std::string>> calls;
    const Runner run = [&calls](const std::string& program,
                                const std::vector<std::string>& args) -> std::optional<Captured> {
        expect(program == "env" && args.size() >= 3 && args[0] == "WAYLAND_DISPLAY=wayland-1" &&
                   args[1] == "QT_QPA_PLATFORM=wayland" && args[2] == "kscreen-doctor",
               "kscreen-doctor runs on the desktop's socket, as a Wayland client");
        calls.emplace_back(args.begin() + 3, args.end());
        return Captured{0, calls.back() == std::vector<std::string>{"-j"} ? docked : ""};
    };
    const auto screens = opensu::host::makeKScreenScreens(run, "wayland-1");
    expect(screens->use("eDP-1").empty(), "switching succeeds");
    expect(calls.back() == std::vector<std::string>{"output.eDP-1.enable",
                                                    "output.eDP-1.priority.1",
                                                    "output.DP-2.disable"},
           "the picked screen on and main, the other off, its mode left as it was");
    expect(screens->use("HDMI-A-1") == "HDMI-A-1 is not connected", "a screen not there");
    const auto readOnly =
        opensu::host::makeReadOnlyScreens(opensu::host::makeKScreenScreens(run, "wayland-1"), "no");
    const std::size_t before = calls.size();
    expect(readOnly->read() && readOnly->use("eDP-1") == "no" && calls.size() == before + 1,
           "a hidden run reads the screens and switches none");
    expect(!opensu::host::makeKScreenScreens(run, "")->read() && calls.size() == before + 1,
           "without a desktop there are no screens to choose, and nothing runs");
}

void sessionShowsOneScreen(const fs::path& drm) {
    const auto connect = [&drm](const std::string& name, const std::string& status,
                                const std::string& modes) {
        fs::create_directories(drm / name);
        std::ofstream{drm / name / "status"} << status << '\n';
        std::ofstream{drm / name / "modes"} << modes;
    };
    fs::create_directories(drm / "card1");
    connect("card1-DP-1", "disconnected", "");
    connect("card1-DP-2", "connected", "1920x1080\n1280x720\n");
    connect("card1-eDP-1", "connected", "1920x1080\n");
    std::vector<bool> forced;
    using opensu::host::ScreenMode;
    std::vector<std::optional<ScreenMode>> asked;
    const auto screens = opensu::host::makeSessionScreens(
        drm, {.forceBuiltIn =
                  [&forced](bool builtIn) {
                      forced.push_back(builtIn);
                  },
              .setMode =
                  [&asked](const std::optional<ScreenMode>& mode) {
                      asked.push_back(mode);
                  },
              .modes =
                  [](const fs::path& connector) {
                      return connector.filename() == "card1-DP-2"
                                 ? std::vector{ScreenMode{3840, 2160, 30}}
                                 : std::vector{ScreenMode{1920, 1080, 120}};
                  }});
    expect(screens->read() ==
               std::vector{Screen{"eDP-1", "Built-in screen", "Up to 1920x1080", false, true},
                           Screen{"DP-2", "DisplayPort (DP-2)", "Up to 1920x1080", true}},
           "a TV is the one Gamescope shows");
    expect(screens->setMode(ScreenMode{3840, 2160, 30}).empty() &&
               !screens->setMode(ScreenMode{1920, 1080, 120}).empty() && asked.size() == 1,
           "the TV takes a mode of its own and none of the built-in screen's");
    expect(screens->use("eDP-1").empty() && forced == std::vector{true} &&
               screens->read().value()[0].inUse && !screens->read().value()[1].inUse,
           "the built-in one is picked over it");
    expect(screens->use("DP-2").empty() && forced.back() == false &&
               screens->read().value()[1].inUse,
           "and the TV is picked back");
    expect(screens->use("DP-1") == "DP-1 is not connected" && forced.size() == 2,
           "a screen not there moves nothing");
    expect(opensu::host::useNextScreen(screens.get()).empty() && forced.back() &&
               opensu::host::useNextScreen(screens.get()).empty() && !forced.back(),
           "the next screen is the other of two, and then the first again");
    connect("card1-DP-2", "disconnected", "");
    expect(opensu::host::useNextScreen(screens.get()) == "No other screen is connected." &&
               !opensu::host::useNextScreen(nullptr).empty(),
           "with one screen it says so");
    expect(screens->read().value()[0].inUse, "the built-in one alone is the one shown");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "screens"};
    sessionShowsOneScreen(scratch.path());
    theAnswerIsRead();
    usingAScreenTurnsTheOthersOff();
    std::printf("screens: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
