// The shortcut router: the quick menu action fires from Ctrl+Tab and from Guide + A, a lone Guide
// tap still reaches the shell as Guide, and the chord does not leak its buttons.
#include <chrono>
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
using Clock = input::PadChords::Clock::time_point;
using namespace std::chrono_literals;

constexpr Clock start{};

gamepad::Event pad(Button button, bool pressed) {
    gamepad::Event event;
    event.kind = gamepad::Event::Kind::Button;
    event.button = button;
    event.pressed = pressed;
    event.source = "/dev/input/event7";
    return event;
}

gamepad::Event guideHold() {
    gamepad::Event event;
    event.kind = gamepad::Event::Kind::Held;
    event.button = Button::Guide;
    event.pressed = true;
    event.source = "/dev/input/event7";
    return event;
}

struct Rig {
    explicit Rig(Button machine = Button::Guide)
        : shortcuts{{}, machine}, volume{std::make_unique<test::FakeMixer>(), {}},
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
                                            .lightScreen =
                                                [this] {
                                                    ++lit;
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
                                            .portAct =
                                                [this](port::PortLink::Act act) {
                                                    if (portRuns) {
                                                        portActs.push_back(act);
                                                    }
                                                    return portRuns;
                                                },
                                            .swapScreens =
                                                [this] {
                                                    ++swaps;
                                                    return std::string{"no other screen"};
                                                },
                                            .showOnTv =
                                                [] {
                                                    return std::string{};
                                                },
                                            .disconnectPad =
                                                [this](const std::string& source) {
                                                    disconnected.push_back(source);
                                                    return std::string{};
                                                },
                                            .closeTapped =
                                                [this](input::Gesture tapped) {
                                                    closedTaps.push_back(tapped);
                                                },
                                            .guideToGame =
                                                [this](const std::string& source) {
                                                    guided.push_back(source);
                                                },
                                            .say =
                                                [this](const std::string& text, bool error) {
                                                    said.emplace_back(text, error);
                                                }}} {
    }

    /// The events `events` leave for the shell's own handlers, as `ShellApp::handleEvents` runs
    /// them.
    std::vector<gamepad::Event> heard(const std::vector<gamepad::Event>& events, Clock at) {
        std::vector<gamepad::Event> left;
        for (const gamepad::Event& event : router.fromPad(events, at)) {
            if (!router.takesGesture(event, at)) {
                left.push_back(event);
            }
        }
        return left;
    }
    std::vector<gamepad::Event> tap(Button button, Clock at) {
        return heard({pad(button, true), pad(button, false)}, at);
    }

    std::vector<std::string> disconnected;
    std::vector<input::Gesture> closedTaps;
    std::vector<std::string> guided;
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
    /// The running game is a fan port with the SDK.
    bool portRuns{false};
    std::vector<port::PortLink::Act> portActs;
    int swaps{0};
    int lit{0};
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

/// A handheld's volume buttons are keys, but its player holds a controller, not a keyboard.
void volumeButtonsAreNoKeyboard() {
    Rig rig;
    input::KeyFrame keys;
    keys.keyDown(input::keys::VolumeUp, false);
    const app::ShortcutRouter::Keys heard = rig.router.fromKeys(keys);
    expect(!heard.any && heard.volume, "a volume button is heard as one, not as a keyboard");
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
    rig.portRuns = true;
    const std::size_t told = rig.said.size();
    chord(rig, Button::Guide, Button::R3);
    expect(rig.portActs == std::vector{port::PortLink::Act::Save} && rig.said.size() == told,
           "on a fan port with the SDK it makes the port's own quick save");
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

void aSecondTapPlaysItsAction() {
    Rig rig{Button::QuickMenu};
    expect(rig.shortcuts.setGesture(input::Gesture::DoubleTapQuickMenu, input::Action::ScreenOff)
               .empty(),
           "Screen off, chosen");
    expect(rig.tap(Button::QuickMenu, start).size() == 2 && rig.screensOff == 0,
           "the first tap is the shell's at once");
    const std::vector<gamepad::Event> second = rig.tap(Button::QuickMenu, start + 200ms);
    expect(rig.screensOff == 1 && second.size() == 1 && !second[0].pressed &&
               rig.closedTaps == std::vector{input::Gesture::DoubleTapQuickMenu},
           "the second closes what it opened, turns the screen off and is no press");
    rig.gameRunning = true;
    static_cast<void>(rig.heard({pad(Button::Guide, true), pad(Button::Guide, false),
                                 pad(Button::Guide, true), pad(Button::Guide, false)},
                                start + 1s));
    expect(rig.swaps == 1, "two taps of Guide swap the screens, in one pass too");
    expect(rig.shortcuts.setGesture(input::Gesture::DoubleTapGuide, std::nullopt).empty(), "none");
    expect(rig.tap(Button::Guide, start + 2s).size() == 2 &&
               rig.tap(Button::Guide, start + 2s + 100ms).size() == 2 && rig.swaps == 1,
           "set to nothing, they are two plain taps");
}

void guidesHoldPlaysItsAction() {
    Rig rig{Button::QuickMenu};
    expect(rig.heard({guideHold()}, start).size() == 1 && rig.swaps == 0, "nothing as shipped");
    expect(rig.shortcuts.setGesture(input::Gesture::HoldGuide, input::Action::GuideToGame).empty(),
           "it takes any action a chord takes");
    static_cast<void>(rig.heard({guideHold()}, start + 1s));
    expect(rig.guided.empty() && !rig.said.empty(), "Guide to the game needs a game");
    rig.gameRunning = true;
    static_cast<void>(rig.heard({guideHold()}, start + 2s));
    expect(rig.guided == std::vector<std::string>{guideHold().source},
           "and presses it on the pad that was held");
}

void onlySwapScreensWorksFromTheDark() {
    Rig rig{Button::QuickMenu};
    expect(rig.shortcuts.setGesture(input::Gesture::HoldGuide, input::Action::SwapScreens).empty(),
           "a hold may swap them");
    rig.router.fromDark({pad(Button::QuickMenu, true), pad(Button::Up, true)}, true, start);
    rig.router.fromDark({pad(Button::Up, false), pad(Button::Right, true)}, true, start + 1s);
    expect(rig.swaps == 1 && rig.lit == 1, "quick settings + Right swaps and lights the screens");
    rig.router.fromDark({pad(Button::Right, false), pad(Button::QuickMenu, false)}, false,
                        start + 2s);
    rig.router.fromDark({pad(Button::Right, true)}, true, start + 3s);
    expect(rig.swaps == 1, "a hand that let go holds nothing for the next dark");
    rig.router.fromDark({}, false, start + 4s);
    rig.router.fromDark({guideHold()}, true, start + 5s);
    expect(rig.swaps == 2, "Guide held does too");
    rig.router.fromDark({}, false, start + 6s);

    rig.router.fromDark({pad(Button::QuickMenu, true), pad(Button::QuickMenu, false)}, true,
                        start + 7s);
    rig.router.fromDark({}, false, start + 7s);
    expect(rig.tap(Button::QuickMenu, start + 7s + 100ms).size() == 2 && rig.screensOff == 0 &&
               rig.quickMenus == 0,
           "a tap that lit the screen is no first tap of another action's");
    rig.router.fromDark({pad(Button::Guide, true)}, true, start + 9s);
    rig.router.fromDark({pad(Button::Guide, false)}, false, start + 9s + 50ms);
    static_cast<void>(rig.tap(Button::Guide, start + 9s + 200ms));
    expect(rig.swaps == 3, "a double tap of Guide does, its first tap in the dark");
}

} // namespace

int main() try {
    ctrlTabOpensTheQuickMenu();
    volumeButtonsAreNoKeyboard();
    guidePlusAOpensTheQuickMenu();
    aLoneGuideTapIsGuide();
    gameActionsTakeChords();
    guideAndRightSwapTheScreens();
    menuActionsPlay();
    aSecondTapPlaysItsAction();
    guidesHoldPlaysItsAction();
    onlySwapScreensWorksFromTheDark();
    std::printf("shortcut_router: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
