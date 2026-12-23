// The shortcut router: the quick menu action fires from Ctrl+Tab and from Guide + A, a lone Guide
// tap still reaches the shell as Guide, and the chord does not leak its buttons.
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "host_fakes.hpp"
#include "input/keyboard_bindings.hpp"
#include "shortcut_router.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using gamepad::Button;
using test::expect;

gamepad::Event pad(Button button, bool pressed) {
    gamepad::Event event;
    event.kind = gamepad::Event::Kind::Button;
    event.button = button;
    event.pressed = pressed;
    event.source = "/dev/input/event7";
    return event;
}

struct Rig {
    Rig()
        : volume{std::make_unique<test::FakeMixer>(), {}},
          router{shortcuts, chords, volume, retro,
                 app::ShortcutRouter::Hooks{.quickMenu =
                                                [this] {
                                                    ++quickMenus;
                                                },
                                            .gameRunning =
                                                [this] {
                                                    return gameRunning;
                                                },
                                            .closeGame =
                                                [this] {
                                                    ++closed;
                                                },
                                            .openDevices =
                                                [this] {
                                                    ++devices;
                                                },
                                            .goHome =
                                                [this] {
                                                    ++homes;
                                                },
                                            .openDownloads =
                                                [this] {
                                                    ++downloads;
                                                },
                                            .openKeyboard =
                                                [this] {
                                                    ++keyboards;
                                                },
                                            .stepBrightness =
                                                [this](int steps) {
                                                    brightness += steps;
                                                    return std::string{};
                                                },
                                            .screenOff =
                                                [this] {
                                                    ++screensOff;
                                                },
                                            .openNowPlaying =
                                                [this] {
                                                    ++nowPlayings;
                                                },
                                            .openGameSettings =
                                                [this] {
                                                    ++gameSettings;
                                                },
                                            .takeScreenshot =
                                                [this] {
                                                    ++screenshots;
                                                },
                                            .swapScreens =
                                                [this] {
                                                    ++swaps;
                                                    return std::string{"no other screen"};
                                                },
                                            .disconnectPad =
                                                [this](const std::string& source) {
                                                    disconnected.push_back(source);
                                                    return std::string{};
                                                },
                                            .say =
                                                [this](const std::string& text, bool error) {
                                                    said.emplace_back(text, error);
                                                }}} {
    }

    std::vector<std::string> disconnected;
    input::Shortcuts shortcuts;
    input::ChordSet chords{shortcuts};
    app::VolumeControl volume;
    /// No launch began, so the game has no control channel.
    app::RetroSession retro{"unused"};
    app::ShortcutRouter router;
    int quickMenus{0};
    bool gameRunning{false};
    int closed{0};
    int devices{0};
    int homes{0};
    int downloads{0};
    int keyboards{0};
    int brightness{0};
    int screensOff{0};
    int nowPlayings{0};
    int gameSettings{0};
    int screenshots{0};
    int swaps{0};
    std::vector<std::pair<std::string, bool>> said;
};

void ctrlTabOpensTheQuickMenu() {
    Rig rig;
    input::KeyFrame keys;
    keys.keyDown(input::keys::LeftControl, false);
    keys.keyDown(input::keys::Tab, false);
    const app::ShortcutRouter::Keys heard = rig.router.fromKeys(keys);
    expect(rig.quickMenus == 0 && heard.any && heard.events.empty() &&
               heard.actions == std::vector<input::Action>{input::Action::QuickMenu},
           "Ctrl+Tab is the action, not a button, and waits for the caller");
    rig.router.act(heard.actions);
    expect(rig.quickMenus == 1, "acting on it opens the quick menu");
}

void guidePlusAOpensTheQuickMenu() {
    Rig rig;
    std::vector<gamepad::Event> out = rig.router.fromPad({pad(Button::Guide, true)});
    expect(out.empty(), "a Guide press waits to see if it is a chord");
    out = rig.router.fromPad({pad(Button::A, true)});
    expect(rig.quickMenus == 1 && out.empty(), "Guide + A is the quick menu and sends no A");
    out = rig.router.fromPad({pad(Button::A, false), pad(Button::Guide, false)});
    expect(rig.quickMenus == 1 && out.empty(), "releasing the chord sends nothing either");
}

void aLoneGuideTapIsGuide() {
    Rig rig;
    static_cast<void>(rig.router.fromPad({pad(Button::Guide, true)}));
    const std::vector<gamepad::Event> out = rig.router.fromPad({pad(Button::Guide, false)});
    expect(rig.quickMenus == 0 && out.size() == 2 && out[0].button == Button::Guide &&
               out[0].pressed && !out[1].pressed,
           "a tap comes out as a press and release of Guide on release");
}

void chord(Rig& rig, Button modifier, Button trigger) {
    static_cast<void>(rig.router.fromPad({pad(modifier, true), pad(trigger, true)}));
    static_cast<void>(rig.router.fromPad({pad(trigger, false), pad(modifier, false)}));
}

void gameActionsTakeChords() {
    Rig rig;
    expect(rig.shortcuts.addChord(input::Action::Devices, input::PadChord{Button::Guide, Button::B})
                   .empty() &&
               rig.shortcuts
                   .addChord(input::Action::CloseGame, input::PadChord{Button::Guide, Button::L1})
                   .empty() &&
               rig.shortcuts
                   .addChord(input::Action::SaveState, input::PadChord{Button::Guide, Button::R3})
                   .empty() &&
               rig.shortcuts.addChord(input::Action::Home, input::PadChord{Button::R3, Button::A})
                   .empty(),
           "the game actions take chords");
    chord(rig, Button::Guide, Button::B);
    expect(rig.devices == 1, "Guide + B opens Devices");
    chord(rig, Button::R3, Button::A);
    expect(rig.homes == 1, "R3 + A goes home");
    expect(rig.shortcuts.chordsOf(input::Action::Downloads).empty() &&
               rig.shortcuts
                   .addChord(input::Action::Downloads, input::PadChord{Button::Guide, Button::R1})
                   .empty(),
           "Downloads ships with no chord and takes one");
    chord(rig, Button::Guide, Button::R1);
    expect(rig.downloads == 1, "Guide + R1 opens Downloads");
    chord(rig, Button::Guide, Button::L1);
    expect(rig.closed == 0 &&
               rig.said.back() ==
                   std::pair<std::string, bool>{"No game is running right now.", false},
           "Close game with no game says so");
    chord(rig, Button::Guide, Button::X);
    expect(rig.keyboards == 0 &&
               rig.said.back() ==
                   std::pair<std::string, bool>{"No game is running right now.", false},
           "Guide + X, the keyboard, needs a game to type into");
    rig.gameRunning = true;
    chord(rig, Button::Guide, Button::L1);
    expect(rig.closed == 1, "with a game it closes it");
    chord(rig, Button::Guide, Button::X);
    expect(rig.keyboards == 1, "Guide + X opens the keyboard over it");
    chord(rig, Button::Guide, Button::R3);
    expect(rig.said.back() == std::pair<std::string, bool>{"the game has no control channel", true},
           "Save state on a game not on opensu-retro is refused with a toast");
    expect(rig.shortcuts
               .addChord(input::Action::DisconnectController,
                         input::PadChord{Button::Guide, Button::Select})
               .empty(),
           "Disconnect controller takes a chord");
    chord(rig, Button::Guide, Button::Select);
    expect(rig.disconnected == std::vector<std::string>{pad(Button::A, true).source},
           "it disconnects the pad the chord was played on");
}

void guideAndRightSwapTheScreens() {
    Rig rig;
    rig.gameRunning = true;
    chord(rig, Button::Guide, Button::Right);
    expect(rig.swaps == 1 &&
               rig.said.back() == std::pair<std::string, bool>{"no other screen", true},
           "Guide + Right swaps the screens over a game, and says why when it cannot");
}

void menuActionsPlay() {
    using input::Action;
    Rig rig;
    rig.router.act({Action::BrightnessUp, Action::BrightnessUp, Action::BrightnessDown,
                    Action::ScreenOff, Action::Screenshot});
    expect(rig.brightness == 1 && rig.screensOff == 1 && rig.screenshots == 1,
           "the brightness, the screen and a screenshot need no game");
    rig.router.act({Action::NowPlaying, Action::GameSettings});
    expect(rig.nowPlayings == 0 && rig.gameSettings == 0 && rig.said.size() == 2,
           "Now playing and Game settings need a game");
    rig.gameRunning = true;
    rig.router.act({Action::NowPlaying, Action::GameSettings});
    expect(rig.nowPlayings == 1 && rig.gameSettings == 1, "with one they open");
}

} // namespace

int main() try {
    ctrlTabOpensTheQuickMenu();
    guidePlusAOpensTheQuickMenu();
    aLoneGuideTapIsGuide();
    gameActionsTakeChords();
    guideAndRightSwapTheScreens();
    menuActionsPlay();
    std::printf("shortcut_router: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
