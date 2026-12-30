// The shortcut table: the shipped defaults (the keys the shell has always bound), the caps the
// prompts show, remapping with its conflict checks, and pad chords told from plain presses.
#include "input/shortcuts.hpp"

#include <cstdio>
#include <set>
#include <string>

#if defined(__linux__)
#include <linux/input-event-codes.h>
#endif

#include "check.hpp"
#include "input/chord_set.hpp"
#include "input/keyboard_bindings.hpp"
#include "input/pad_chords.hpp"
#include "input/pad_gestures.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::input;
using opensu::gamepad::Button;
using opensu::gamepad::Event;
using opensu::test::expect;
using opensu::test::need;

void promptsNameTheBoundKeys() {
    const Shortcuts shortcuts;
    expect(shortcuts.keyLabelForGlyph("A") == "Enter", "A confirms with Enter");
    expect(shortcuts.keyLabelForGlyph("B") == "Esc", "B backs out with Escape");
    expect(shortcuts.keyLabelForGlyph("X") == "F", "X refreshes with F");
    expect(shortcuts.keyLabelForGlyph("Y") == "Y", "Y shows details with Y");
    expect(shortcuts.keyLabelForGlyph("-") == "Tab", "the layout prompt, Select, is Tab");
    expect(shortcuts.keyLabelForGlyph("+") == "E", "the menu prompt, Start, is E");
    expect(shortcuts.keyLabelForGlyph("LB") == "Q" && shortcuts.keyLabelForGlyph("RB") == "R",
           "the shoulders are two letters, one each way");
    expect(shortcuts.keyLabelFor(Button::Up) == "Up" &&
               shortcuts.keyLabelFor(Button::Left) == "Left",
           "a direction shows its arrow");
    expect(shortcuts.keyLabelFor(Button::Search) == "S", "the search's cap is S");
    expect(shortcuts.keyLabelFor(Button::Guide) == "Shift+Tab", "Guide's cap is its chord");
    expect(!shortcuts.keyLabelForGlyph("LT") && !shortcuts.keyLabelForGlyph(""),
           "a button no key reaches, or an unknown glyph, has no key");
    expect(buttonOfGlyph("RB") == Button::R1 && buttonOfGlyph("Q") == Button::None,
           "glyph keys map to buttons");
    expect(glyphOf(Button::Select) == "-" && glyphOf(Button::L2) == "LT" &&
               glyphOf(Button::Up) == "UP" &&
               buttonOfGlyph(glyphOf(Button::Start)) == Button::Start,
           "every button has a glyph key, and it maps back");
}

/// A keyboard that holds the keys it is given: `held` are down, `fresh` went down this frame and
/// `gone` came up in it.
class FakeKeys final : public KeySource {
  public:
    FakeKeys(std::set<int> held, std::set<int> fresh, std::set<int> gone = {})
        : held_{std::move(held)}, fresh_{std::move(fresh)}, gone_{std::move(gone)} {
    }
    bool down(int key) const override {
        return held_.contains(key);
    }
    bool pressed(int key) const override {
        return fresh_.contains(key);
    }
    bool released(int key) const override {
        return gone_.contains(key);
    }

  private:
    std::set<int> held_;
    std::set<int> fresh_;
    std::set<int> gone_;
};

bool presses(const Shortcuts& shortcuts, const FakeKeys& keys, Action action) {
    HeldKeys held;
    for (const ActionEdge& edge : shortcuts.keyEdges(keys, held)) {
        if (edge.action == action && edge.pressed) {
            return true;
        }
    }
    return false;
}

void aReleaseEndsWhatItsPressStarted() {
    const Shortcuts s;
    HeldKeys held;
    const std::vector<ActionEdge> down =
        s.keyEdges(FakeKeys{{keys::LeftShift, keys::Tab}, {keys::LeftShift, keys::Tab}}, held);
    expect(down.size() == 1 && down[0].action == Action::Guide && down[0].pressed,
           "Shift and Tab down together press Guide");
    const std::vector<ActionEdge> up =
        s.keyEdges(FakeKeys{{}, {}, {keys::LeftShift, keys::Tab}}, held);
    expect(up.size() == 1 && up[0].action == Action::Guide && !up[0].pressed && held.empty(),
           "both up in one frame release Guide, though Shift is no longer down");
    (void)s.keyEdges(FakeKeys{{keys::LeftShift, keys::Tab}, {keys::LeftShift, keys::Tab}}, held);
    (void)s.keyEdges(FakeKeys{{keys::Tab}, {}, {keys::LeftShift}}, held);
    const std::vector<ActionEdge> late = s.keyEdges(FakeKeys{{}, {}, {keys::Tab}}, held);
    expect(late.size() == 1 && late[0].action == Action::Guide && !late[0].pressed,
           "Shift let go first, Tab's release still ends Guide and selects nothing");
}

void shippedKeysAreUnchanged() {
    const Shortcuts s;
    expect(presses(s, FakeKeys{{keys::Tab}, {keys::Tab}}, Action::Select), "Tab opens the layout");
    expect(presses(s, FakeKeys{{keys::Menu}, {keys::Menu}}, Action::Start),
           "Menu asks for the menu");
    expect(presses(s, FakeKeys{{keys::LeftShift, keys::F10}, {keys::F10}}, Action::Start),
           "and Shift+F10");
    expect(!presses(s, FakeKeys{{keys::F10}, {keys::F10}}, Action::Start), "a bare F10 does not");
    expect(!presses(s, FakeKeys{{keys::LeftShift, keys::Tab}, {keys::Tab}}, Action::Select),
           "Shift+Tab is Guide's chord and does not open the menu");
    expect(presses(s, FakeKeys{{keys::LeftShift, keys::Tab}, {keys::Tab}}, Action::Guide),
           "Shift+Tab is Guide");
    expect(presses(s, FakeKeys{{keys::LeftControl, keys::Tab}, {keys::Tab}}, Action::QuickMenu) &&
               !presses(s, FakeKeys{{keys::LeftControl, keys::Tab}, {keys::Tab}}, Action::Select),
           "Ctrl+Tab is the quick menu, not the menu");
    expect(presses(s, FakeKeys{{keys::Enter}, {keys::Enter}}, Action::Confirm), "Enter confirms");
    expect(presses(s, FakeKeys{{keys::LeftControl, keys::F}, {keys::F}}, Action::Search) &&
               !presses(s, FakeKeys{{keys::LeftControl, keys::F}, {keys::F}}, Action::X),
           "Ctrl+F is the search, not X");
    expect(presses(s, FakeKeys{{keys::F}, {keys::F}}, Action::X), "a bare F is X");
    expect(presses(s, FakeKeys{{keys::VolumeUp}, {keys::VolumeUp}}, Action::VolumeUp) &&
               presses(s, FakeKeys{{keys::VolumeDown}, {keys::VolumeDown}}, Action::VolumeDown) &&
               presses(s, FakeKeys{{keys::Mute}, {keys::Mute}}, Action::VolumeMute),
           "the device's own volume keys change the volume");
    expect(x11Name(keys::VolumeUp) == "XF86AudioRaiseVolume", "the volume keys have their X names");
#if defined(__linux__)
    expect(evdevCode(keys::Mute) == KEY_MUTE, "the volume keys have their evdev codes");
#endif
    expect(!s.actionFor(Combo{keys::Q, true, false}),
           "Ctrl+Q is no shortcut: the OS's own close quits " OPENSU_DISPLAY_NAME);
    expect(presses(s, FakeKeys{{keys::Q}, {keys::Q}}, Action::L1) &&
               presses(s, FakeKeys{{keys::LeftBracket}, {keys::LeftBracket}}, Action::L1) &&
               presses(s, FakeKeys{{keys::R}, {keys::R}}, Action::R1) &&
               presses(s, FakeKeys{{keys::RightBracket}, {keys::RightBracket}}, Action::R1),
           "both pairs step the tabs both ways");
    ShortcutOverrides picked;
    picked.keys[Action::Y] = {Combo{keys::Q}};
    const Shortcuts own{picked};
    expect(own.actionFor(Combo{keys::Q}) == Action::Y && own.keyLabelForGlyph("LB") == "[",
           "a key the player gave another action stays theirs");
    expect(!s.actionFor(Combo{keys::W}) && !s.actionFor(Combo{keys::A}) &&
               !s.actionFor(Combo{keys::D}),
           "only the arrows move focus: no WASD");
    expect(presses(s, FakeKeys{{keys::S}, {keys::S}}, Action::Search) &&
               presses(s, FakeKeys{{keys::Slash}, {keys::Slash}}, Action::Search),
           "S and the slash open the search");
    expect(!presses(s, FakeKeys{{keys::LeftControl, keys::Up}, {keys::Up}}, Action::Up) &&
               presses(s, FakeKeys{{keys::LeftControl, keys::Up}, {keys::Up}}, Action::VolumeUp),
           "Ctrl+Up is the volume, not up");
    expect(presses(s, FakeKeys{{keys::LeftControl, keys::M}, {keys::M}}, Action::VolumeMute),
           "Ctrl+M mutes");
}

void everyActionHasAHandlerNameAndKey() {
    const Shortcuts s;
    std::set<std::string> spellings;
    for (const Action action : allActions) {
        expect(!label(action).empty() && actionOf(spelling(action)) == action,
               "an action has a label and a spelling that finds it");
        spellings.insert(std::string{spelling(action)});
        const bool gameAction = action == Action::CloseGame || action == Action::SaveState ||
                                action == Action::LoadState || action == Action::ResetGame ||
                                action == Action::Devices || action == Action::Home ||
                                action == Action::Downloads || action == Action::BrightnessUp ||
                                action == Action::BrightnessDown || action == Action::ScreenOff ||
                                action == Action::NowPlaying || action == Action::GameSettings ||
                                action == Action::Screenshot || action == Action::ShowOnTv;
        const bool padOnly = action == Action::Keyboard || action == Action::GuideToGame ||
                             action == Action::DisconnectController ||
                             action == Action::SwapScreens;
        expect(s.primary(action).has_value() != (gameAction || padOnly),
               "an action has a key, but the game actions, the keyboard and Guide to the game ship "
               "without one");
        expect(buttonOf(action).has_value() ==
                   !(action == Action::VolumeUp || action == Action::VolumeDown ||
                     action == Action::VolumeMute || action == Action::QuickMenu || padOnly ||
                     gameAction),
               "an action is a pad button or one of the shell's own");
        expect(!gameAction ||
                   (worksInGame(action) && takesPadChord(action) && s.chordsOf(action).empty()),
               "a game action works over a game and takes a chord, none shipped");
    }
    expect(spellings.size() == allActions.size(), "spellings are distinct");
    expect(!actionOf("nothing"), "an unknown spelling is none");
    for (const KeyBinding& binding : s.bindings()) {
        expect(keyName(binding.combo.key).has_value(), "every shipped key can be named");
    }
}

void keysAreAddedAndRemoved() {
    Shortcuts s;
    expect(s.addKey(Action::VolumeMute, Combo{keys::F9}).empty(), "a free key is added");
    expect(s.keysOf(Action::VolumeMute) ==
               std::vector<Combo>{Combo{keys::M, true, false}, Combo{keys::Mute}, Combo{keys::F9}},
           "beside the key it had, which prompts still show");
    expect(s.actionFor(Combo{keys::F9}) == Action::VolumeMute, "and it plays the action");
    expect(s.overrides().keys.size() == 1, "one override is kept");
    s.removeKey(Action::VolumeMute, Combo{keys::F9});
    expect(s.overrides().keys.empty(), "back to the shipped list keeps no override");
    s.removeKey(Action::Confirm, Combo{keys::Enter});
    expect(s.primary(Action::Confirm) == Combo{keys::Space} && !s.actionFor(Combo{keys::Enter}),
           "removing the first makes the next the one prompts show");
    expect(s.keyLabelFor(Button::A) == "Space", "the prompts follow");
    s.removeKey(Action::Confirm, Combo{keys::Space});
    expect(s.keysOf(Action::Confirm).empty() && s.overrides().keys.at(Action::Confirm).empty(),
           "an action can be left with no key, kept as an empty list");
    s.resetKeys(Action::Confirm);
    expect(s.keysOf(Action::Confirm) ==
                   std::vector<Combo>{Combo{keys::Enter}, Combo{keys::Space}} &&
               s.overrides().keys.empty(),
           "reset puts the shipped keys back");
}

void conflictsAreRefused() {
    Shortcuts s;
    const std::string taken = s.addKey(Action::VolumeMute, Combo{keys::E});
    expect(taken.find("already Menu") != std::string::npos, "naming who has the key");
    expect(s.keysOf(Action::VolumeMute) ==
               std::vector<Combo>{Combo{keys::M, true, false}, Combo{keys::Mute}},
           "and nothing changed");
    expect(!s.addKey(Action::VolumeUp, Combo{keys::LeftShift}).empty(),
           "a modifier alone is refused");
    expect(!s.addKey(Action::VolumeUp, Combo{keys::LeftAlt}).empty(), "so is a key no cap names");
    expect(s.addKey(Action::VolumeMute, Combo{keys::E, true, false}).empty(),
           "the same key with Ctrl is another combination");
    expect(s.addKey(Action::VolumeMute, Combo{keys::E, true, false}).empty() &&
               s.keysOf(Action::VolumeMute).size() == 3,
           "adding it again is fine and adds nothing");
}

void padChordsAreAddedAndRemoved() {
    Shortcuts s;
    expect(s.chordsOf(Action::VolumeUp) == std::vector<PadChord>{{Button::Guide, Button::Up}},
           "the default chord");
    expect(s.chordsOf(Action::Confirm).empty(), "a button action has none");
    expect(!s.addChord(Action::Confirm, PadChord{Button::L2, Button::A}).empty(),
           "a button action takes no chord");
    expect(!s.addChord(Action::VolumeUp, PadChord{Button::None, Button::B}).empty(),
           "a chord needs a held button");
    expect(!s.addChord(Action::VolumeUp, PadChord{Button::L2, Button::L2}).empty(), "not itself");
    expect(!s.addChord(Action::VolumeUp, PadChord{Button::Guide, Button::Down}).empty(),
           "another action's chord is refused");
    expect(s.addChord(Action::VolumeUp, PadChord{Button::R2, Button::Up}).empty() &&
               s.chordsOf(Action::VolumeUp) ==
                   std::vector<PadChord>{{Button::Guide, Button::Up}, {Button::R2, Button::Up}},
           "a free chord is added beside the shipped one");
    expect(s.actionFor(PadChord{Button::R2, Button::Up}) == Action::VolumeUp &&
               s.actionFor(PadChord{Button::Guide, Button::Up}) == Action::VolumeUp,
           "both play it");
    expect(describe(PadChord{Button::R2, Button::Up}) == "R2 + Up", "its name");
    s.removeChord(Action::VolumeUp, PadChord{Button::Guide, Button::Up});
    expect(s.chordsOf(Action::VolumeUp) == std::vector<PadChord>{{Button::R2, Button::Up}},
           "the shipped one can be removed");
    expect(s.addChord(Action::VolumeDown, PadChord{Button::Start, Button::A}).empty(),
           "any button can be the held one, Start too");
    s.resetChords(Action::VolumeUp);
    expect(s.chordsOf(Action::VolumeUp) == std::vector<PadChord>{{Button::Guide, Button::Up}} &&
               s.overrides().pads.size() == 1,
           "one action's chords go back as shipped");
    s.resetChords();
    expect(s.overrides() == ShortcutOverrides{}, "reset puts back the defaults");
}

void theChordButtonMovesTheGlobalChords() {
    Shortcuts s;
    expect(s.chordButton() == Button::Guide, "Guide starts the chords by default");
    expect(s.addChord(Action::Devices, PadChord{Button::Guide, Button::B}).empty() &&
               s.addChord(Action::Home, PadChord{Button::L2, Button::B}).empty(),
           "a chord of the player's on Guide and one on L2");
    expect(s.setChordButton(Button::L4).empty() && s.chordButton() == Button::L4 &&
               s.chordsOf(Action::QuickMenu) == std::vector<PadChord>{{Button::L4, Button::A}} &&
               s.chordsOf(Action::Devices) == std::vector<PadChord>{{Button::L4, Button::B}} &&
               s.chordsOf(Action::Home) == std::vector<PadChord>{{Button::L2, Button::B}} &&
               s.chordsOn(Button::Guide).empty(),
           "a new chord button takes the shipped chords and the player's own on the old one");
    expect(!s.setChordButton(Button::A).empty() && s.chordButton() == Button::L4,
           "a face button cannot start them");
    expect(s.addChord(Action::Downloads, PadChord{Button::Select, Button::Up}).empty() &&
               !s.setChordButton(Button::Select).empty() && s.chordButton() == Button::L4,
           "a move that would make two chords one is refused");
    expect(s.setChordButton(Button::None).empty() && s.chordButton() == Button::None &&
               s.chordsOf(Action::QuickMenu).empty() && s.chordsOf(Action::Devices).empty() &&
               s.chordsOf(Action::Home) == std::vector<PadChord>{{Button::L2, Button::B}},
           "none turns the global chords off and leaves chords on other buttons");
    Shortcuts ally{{}, Button::QuickMenu};
    expect(ally.chordButton() == Button::QuickMenu &&
               ally.chordsOf(Action::VolumeUp) ==
                   std::vector<PadChord>{{Button::QuickMenu, Button::Up},
                                         {Button::Guide, Button::Up}},
           "a ROG Ally's start from quick settings, and from Guide for a pad connected to it");
    const std::vector<PadChord> swaps{{Button::QuickMenu, Button::Right},
                                      {Button::Guide, Button::Right}};
    expect(ally.chordsOf(Action::SwapScreens) == swaps, "Swap screens is on both like the others");
    expect(describe(swaps.front()) == "Quick settings + Right", "named as the player knows it");
    expect(ally.addChord(Action::VolumeUp, PadChord{Button::L4, Button::Up}).empty(), "one added");
    ally.removeChord(Action::VolumeUp, PadChord{Button::L4, Button::Up});
    expect(!ally.overrides().pads.contains(Action::VolumeUp),
           "and gone again leaves the machine's shipped chords and no override");
    ShortcutOverrides off;
    off.chordButton = Button::None;
    expect(Shortcuts{off, Button::QuickMenu}.chordsOf(Action::SwapScreens).empty(),
           "a player who picks none has none");
    ShortcutOverrides picked;
    picked.chordButton = Button::Select;
    expect(Shortcuts{picked, Button::QuickMenu}.chordsOf(Action::Keyboard) ==
               std::vector<PadChord>{{Button::Select, Button::X}},
           "the player's pick wins over the machine's");
}

void quickMenuHasItsDefaults() {
    const Shortcuts s;
    expect(s.chordsOf(Action::QuickMenu) == std::vector<PadChord>{{Button::Guide, Button::A}},
           "Guide + A is the quick menu on a pad");
    expect(s.primary(Action::QuickMenu) == Combo{keys::Tab, true, false}, "Ctrl+Tab on a keyboard");
    expect(worksInGame(Action::QuickMenu) && takesPadChord(Action::QuickMenu),
           "it works over a game and takes a chord");
    Shortcuts changed;
    expect(changed.addKey(Action::QuickMenu, Combo{keys::F9}).empty() &&
               changed.overrides().keys.at(Action::QuickMenu) ==
                   std::vector<Combo>{Combo{keys::Tab, true, false}, Combo{keys::F9}},
           "it takes more keys like any action");
    expect(!changed.addKey(Action::Guide, Combo{keys::F9}).empty(), "and holds its key");
}

void pasteIsCtrlVCommandVOrShiftInsert() {
    using opensu::input::KeyFrame;
    using opensu::input::pastePressed;
    namespace keys = opensu::input::keys;
    const auto with = [](int held, int key) {
        KeyFrame frame;
        frame.keyDown(held, false);
        frame.keyDown(key, false);
        return pastePressed(frame);
    };
    expect(with(keys::LeftControl, keys::V) && with(keys::RightControl, keys::V), "Ctrl+V");
    expect(with(keys::LeftSuper, keys::V), "Command+V");
    expect(with(keys::LeftShift, keys::Insert), "Shift+Insert");
    expect(!with(keys::LeftShift, keys::V), "Shift+V is a capital");
    KeyFrame held;
    held.keyDown(keys::LeftControl, false);
    held.keyDown(keys::V, false);
    held.nextFrame();
    expect(!pastePressed(held), "a held V pastes once");
}

void combosHaveNames() {
    expect(describe(Combo{keys::Tab, false, true}) == "Shift+Tab", "a modified cap");
    expect(describe(Combo{keys::F5, true, true}) == "Ctrl+Shift+F5", "both modifiers");
    expect(comboNamed("ctrl+Up") == Combo{keys::Up, true, false}, "a spelled combination");
    expect(comboNamed("m") == Combo{keys::M}, "a letter");
    expect(describe(Combo{keys::F4, false, false, true}) == "Alt+F4" &&
               comboNamed("alt+F4") == Combo{keys::F4, false, false, true} &&
               comboNamed("ctrl+alt+tab") == Combo{keys::Tab, true, false, true},
           "Alt, for a key a mapping sends, round-trips its name");
    expect(!comboNamed("ctrl+nothing") && !comboNamed(""), "unknown names");
    for (const int key : bindableKeys()) {
        const std::string name = need(keyName(key), "a key name");
        expect(comboNamed(name) == Combo{key}, "every bindable key round-trips its name");
    }
}

Event press(Button button, bool pressed = true) {
    Event event;
    event.button = button;
    event.pressed = pressed;
    return event;
}

constexpr PadChords::Clock::time_point start{};

void guideIsATapOrAModifier() {
    using namespace std::chrono_literals;
    const Shortcuts s;
    const ChordSet set{s};
    PadChords chords{set};
    auto fed = chords.feed({press(Button::Guide)}, start);
    expect(fed.events.empty() && fed.actions.empty(), "Guide waits for its release");
    fed = chords.feed({press(Button::Guide, false)}, start + 100ms);
    expect(fed.events.size() == 2 && fed.events[0].button == Button::Guide &&
               fed.events[0].pressed && fed.events[1].button == Button::Guide &&
               !fed.events[1].pressed,
           "a tap comes out as a press and a release");
    fed = chords.feed({press(Button::Guide)}, start + 1s);
    fed = chords.feed({press(Button::Guide, false)}, start + 1s + holdDelay);
    expect(fed.events.empty(), "held for the hold delay and let go alone, Guide does nothing");
    fed = chords.feed({press(Button::Guide)}, start + 2s);
    fed = chords.feed({press(Button::A)}, start + 2s);
    expect(fed.events.empty() && fed.actions == std::vector{Action::QuickMenu},
           "Guide with A is the quick menu and no A press");
    fed = chords.feed({press(Button::A, false), press(Button::Guide, false)}, start + 2s);
    expect(fed.events.empty() && fed.actions.empty(), "its release is swallowed with the chord");
    fed =
        chords.feed({press(Button::Guide), press(Button::B), press(Button::B, false)}, start + 3s);
    expect(fed.events.size() == 3 && fed.events[0].button == Button::Guide &&
               fed.events[0].pressed && fed.events[1].button == Button::B && fed.actions.empty(),
           "Guide with a button that is no chord lets Guide out first, then the button");
    fed = chords.feed({press(Button::Guide, false)}, start + 3s);
    expect(fed.events.size() == 1 && fed.events[0].button == Button::Guide &&
               !fed.events[0].pressed,
           "and then Guide's release is a plain release");
}

void chordsAreToldFromPresses() {
    // L2 as a modifier is the player's choice; the shipped chords hold Guide.
    Shortcuts s;
    expect(s.addChord(Action::VolumeUp, PadChord{Button::L2, Button::Up}).empty() &&
               s.addChord(Action::VolumeMute, PadChord{Button::L2, Button::Left}).empty(),
           "the volume chords are added on L2");
    const ChordSet set{s};
    PadChords chords{set};
    auto fed = chords.feed({press(Button::Up), press(Button::Up, false)}, start);
    expect(fed.events.size() == 2 && fed.actions.empty(), "Up alone is Up");
    fed = chords.feed({press(Button::L2)}, start);
    expect(fed.events.empty() && fed.actions.empty(), "the modifier waits");
    fed = chords.feed({press(Button::Up), press(Button::Up, false)}, start);
    expect(fed.events.empty() && fed.actions == std::vector{Action::VolumeUp},
           "Up with L2 held is the volume and no button press");
    fed = chords.feed({press(Button::Left)}, start);
    expect(fed.actions == std::vector{Action::VolumeMute}, "Left is mute");
    fed =
        chords.feed({press(Button::Left, false), press(Button::A), press(Button::A, false)}, start);
    expect(fed.actions.empty() && fed.events.size() == 2,
           "a button that is no chord with L2 passes, its swallowed twin released silently");
    fed = chords.feed({press(Button::L2, false), press(Button::Up)}, start);
    expect(fed.events.size() == 1 && fed.events[0].button == Button::Up && fed.actions.empty(),
           "after a chord L2's release is swallowed, and Up is Up again");
    fed = chords.feed({press(Button::Up, false)}, start);
    expect(fed.events.size() == 1, "and its release passes");

    Event otherPad = press(Button::L2);
    otherPad.source = "/dev/input/event7";
    fed = chords.feed({otherPad, press(Button::Up)}, start);
    expect(fed.actions.empty() && fed.events.size() == 1 && fed.events[0].button == Button::Up,
           "a modifier on one pad starts no chord on another");

    Event connected;
    connected.kind = Event::Kind::Connected;
    fed = chords.feed({connected}, start);
    expect(fed.events.size() == 1, "other events pass through");
}

void triggersAreTheBoundChords() {
    Shortcuts s;
    const ChordSet set{s};
    const opensu::gamepad::ChordTriggers shipped = set.triggers();
    expect(shipped.holdDelay == holdDelay && shipped.chords.size() == 7 &&
               shipped.chords.contains(PadChord{Button::Guide, Button::A}),
           "the gate is given every bound chord and the hold delay");
    s.removeChord(Action::VolumeUp, PadChord{Button::Guide, Button::Up});
    expect(s.addChord(Action::VolumeUp, PadChord{Button::R3, Button::Up}).empty() &&
               set.triggers().chords.contains(PadChord{Button::R3, Button::Up}) &&
               !set.triggers().chords.contains(PadChord{Button::Guide, Button::Up}),
           "and follows a change");
}

void chordsOnAModifier() {
    Shortcuts s;
    expect(s.chordsOn(Button::Guide) ==
               std::vector<ChordBinding>{{Action::QuickMenu, {Button::Guide, Button::A}},
                                         {Action::VolumeUp, {Button::Guide, Button::Up}},
                                         {Action::VolumeDown, {Button::Guide, Button::Down}},
                                         {Action::VolumeMute, {Button::Guide, Button::Left}},
                                         {Action::Keyboard, {Button::Guide, Button::X}},
                                         {Action::GuideToGame, {Button::Guide, Button::Y}},
                                         {Action::SwapScreens, {Button::Guide, Button::Right}}},
           "Guide holds the shipped chords, in action order");
    s.removeChord(Action::VolumeMute, PadChord{Button::Guide, Button::Left});
    expect(s.addChord(Action::CloseGame, PadChord{Button::L2, Button::X}).empty() &&
               s.addChord(Action::VolumeMute, PadChord{Button::L2, Button::Left}).empty(),
           "two chords move to L2");
    expect(s.chordsOn(Button::L2) ==
               std::vector<ChordBinding>{{Action::VolumeMute, {Button::L2, Button::Left}},
                                         {Action::CloseGame, {Button::L2, Button::X}}},
           "L2 lists exactly its own");
    expect(s.chordsOn(Button::Guide).size() == 6, "and Guide no longer the moved one");
    expect(s.chordsOn(Button::A).empty(), "a button no chord starts with holds none");
}

void gesturesHaveActions() {
    Shortcuts s;
    expect(s.actionFor(Gesture::DoubleTapGuide) == Action::SwapScreens &&
               !s.actionFor(Gesture::HoldGuide) && !s.actionFor(Gesture::HoldQuickMenu) &&
               !s.actionFor(Gesture::DoubleTapQuickMenu),
           "Guide twice swaps the screens; the others ship doing nothing");
    expect(s.setGesture(Gesture::HoldGuide, Action::Screenshot).empty() &&
               s.setGesture(Gesture::DoubleTapGuide, std::nullopt).empty() &&
               s.actionFor(Gesture::HoldGuide) == Action::Screenshot &&
               !s.actionFor(Gesture::DoubleTapGuide),
           "each takes a chord's action or nothing");
    expect(!s.setGesture(Gesture::HoldGuide, Action::Confirm).empty() &&
               s.actionFor(Gesture::HoldGuide) == Action::Screenshot,
           "and none a chord does not take");
    expect(s.setChordButton(Button::L4).empty() && s.overrides().gestures.size() == 2,
           "another chord button leaves them");
    expect(s.setGesture(Gesture::HoldGuide, std::nullopt).empty() &&
               s.overrides().gestures.size() == 1,
           "the shipped action is no override");
    s.resetChords();
    expect(!s.actionFor(Gesture::DoubleTapGuide), "restoring the chords leaves them");
    for (const Gesture gesture : allGestures) {
        expect(!label(gesture).empty() && gestureSpelled(spelling(gesture)) == gesture,
               "a gesture has a label and a spelling that finds it");
    }
    expect(!gestureSpelled("nothing"), "an unknown spelling is none");
}

void aSecondTapIsTold() {
    using namespace std::chrono_literals;
    PadGestures gestures;
    expect(!gestures.feed(press(Button::Guide), start) &&
               !gestures.feed(press(Button::Guide, false), start),
           "one tap is no gesture");
    expect(gestures.feed(press(Button::Guide), start + 299ms) == Gesture::DoubleTapGuide,
           "a second within the time is");
    expect(!gestures.feed(press(Button::Guide), start + 400ms), "a third begins again");
    expect(!gestures.feed(press(Button::Guide), start + 700ms), "one too late is a first");
    expect(!gestures.feed(press(Button::QuickMenu), start + 750ms) &&
               gestures.feed(press(Button::QuickMenu), start + 800ms) ==
                   Gesture::DoubleTapQuickMenu,
           "two buttons are no double tap, quick settings twice is its own");
    expect(!gestures.feed(press(Button::Guide), start + 1s) &&
               !gestures.feed(press(Button::A), start + 1s + 50ms) &&
               !gestures.feed(press(Button::Guide), start + 1s + 100ms),
           "a button between them parts them");
    Event other = press(Button::Guide);
    other.source = "/dev/input/event7";
    expect(!gestures.feed(other, start + 1s + 150ms), "and so does another pad");
    Event hold;
    hold.kind = Event::Kind::Held;
    hold.button = Button::Guide;
    hold.pressed = true;
    expect(gestures.feed(hold, start + 2s) == Gesture::HoldGuide, "Guide's hold is told at once");
    hold.button = Button::QuickMenu;
    expect(gestures.feed(hold, start + 3s) == Gesture::HoldQuickMenu, "and quick settings'");
}

void quickSettingsIsHeldOnceItIsDown() {
    using namespace std::chrono_literals;
    const Shortcuts s{{}, Button::QuickMenu};
    const ChordSet set{s};
    PadChords chords{set};
    auto fed = chords.feed({press(Button::QuickMenu), press(Button::QuickMenu, false)}, start);
    expect(fed.events.size() == 2 && !chords.longHeld(start), "down and up at once is a tap");
    static_cast<void>(chords.feed({press(Button::QuickMenu)}, start + 1s));
    expect(chords.longHeld(start + 1s + quickMenuHoldDelay) == Button::QuickMenu,
           "still down, its chords are listed at once");
    Event hold;
    hold.kind = Event::Kind::Held;
    hold.button = Button::Guide;
    hold.pressed = true;
    fed = chords.feed({hold}, start + 1s + 100ms);
    expect(fed.events.size() == 1 && chords.longHeld(start + 1s + 100ms) == Button::QuickMenu,
           "a Guide hold passes and lets no modifier out");
    fed = chords.feed({press(Button::QuickMenu, false)}, start + 1s + 100ms);
    expect(fed.events.empty() && !chords.longHeld(start + 1s + 100ms),
           "let go, the list goes and nothing opens");
}

void aHoldLetGoAloneIsTold() {
    using namespace std::chrono_literals;
    Shortcuts s{{}, Button::QuickMenu};
    const ChordSet set{s};
    PadChords chords{set};
    const auto let = [&](Button button, std::chrono::milliseconds held) {
        static_cast<void>(chords.feed({press(button)}, start));
        return chords.feed({press(button, false)}, start + held).events;
    };
    expect(let(Button::QuickMenu, 1s).empty(), "a hold set to nothing is not told");
    expect(s.setGesture(Gesture::HoldQuickMenu, Action::Screenshot).empty() &&
               s.setGesture(Gesture::HoldGuide, Action::Home).empty(),
           "given actions");
    const std::vector<Event> quick = let(Button::QuickMenu, 1s);
    expect(quick.size() == 1 && quick[0].kind == Event::Kind::Held &&
               quick[0].button == Button::QuickMenu,
           "held and let go alone, it is told once");
    expect(let(Button::QuickMenu, 0ms).size() == 2, "a tap stays a tap");
    const std::vector<Event> guide = let(Button::Guide, 1s);
    expect(guide.size() == 1 && guide[0].kind == Event::Kind::Held,
           "so is Guide, though no chord starts with it");
    static_cast<void>(chords.feed({press(Button::QuickMenu)}, start));
    const auto chord = chords.feed({press(Button::A), press(Button::A, false)}, start + 1s);
    expect(chord.actions == std::vector{Action::QuickMenu} &&
               chords.feed({press(Button::QuickMenu, false)}, start + 2s).events.empty(),
           "a hold that played a chord is no hold");
}

void aLongHoldIsReportedUntilItEnds() {
    const Shortcuts s;
    const ChordSet set{s};
    PadChords chords{set};
    static_cast<void>(chords.feed({press(Button::Guide)}, start));
    expect(!chords.longHeld(start + holdDelay - std::chrono::milliseconds{1}),
           "no long hold under the hold delay");
    expect(chords.longHeld(start + holdDelay) == Button::Guide, "Guide held for the delay");
    expect(chords.longHeld(start + std::chrono::seconds{3}) == Button::Guide, "until it ends");
    auto fed = chords.feed({press(Button::A)}, start + std::chrono::seconds{3});
    expect(fed.actions == std::vector{Action::QuickMenu} &&
               !chords.longHeld(start + std::chrono::seconds{3}),
           "a chord plays and ends it");
    fed = chords.feed({press(Button::A, false), press(Button::Guide, false)},
                      start + std::chrono::seconds{4});
    expect(fed.events.empty() && fed.actions.empty(), "the releases are swallowed");

    static_cast<void>(chords.feed({press(Button::Guide)}, start + std::chrono::seconds{5}));
    expect(chords.longHeld(start + std::chrono::seconds{6}) == Button::Guide, "held again");
    fed = chords.feed({press(Button::Guide, false)}, start + std::chrono::seconds{6});
    expect(fed.events.empty() && !chords.longHeld(start + std::chrono::seconds{6}),
           "a long Guide hold released alone ends it and is no Guide press");
}

void gameChordsJoinTheShells() {
    using namespace std::chrono_literals;
    const Shortcuts s;
    ChordSet set{s};
    const PadChord save{Button::Select, Button::R1};
    const PadChord hotkey{Button::Start, Button::A};
    const PadChord taken{Button::Guide, Button::A};
    set.setGame({ChordMapping{save, Action::SaveState},
                 ChordMapping{hotkey, PadOutput{Button::Select, Button::Start}},
                 ChordMapping{taken, PadOutput{Button::X}}});
    const opensu::gamepad::ChordTriggers triggers = set.triggers();
    expect(triggers.chords.contains(save) && triggers.chords.contains(hotkey) &&
               triggers.chords.size() == 9,
           "the gates are given the game's chords beside the shell's");
    expect(set.actionFor(save) == Action::SaveState && !set.actionFor(hotkey) &&
               set.actionFor(taken) == Action::QuickMenu,
           "a game chord's action plays, one that sends buttons does not, and the shell's wins");
    expect(set.on(Button::Start) ==
               std::vector<ChordListing>{{hotkey, "Sends Select + Start", true}},
           "Start lists the game chord it holds");
    expect(set.on(Button::Guide).size() == 7, "a game chord the shell has is not listed");

    PadChords chords{set};
    auto fed = chords.feed({press(Button::Select), press(Button::R1)}, start);
    expect(fed.events.empty() && fed.actions == std::vector{Action::SaveState},
           "Select + R1 saves the state");
    static_cast<void>(chords.feed({press(Button::R1, false), press(Button::Select, false)}, start));
    fed = chords.feed({press(Button::Start), press(Button::A)}, start + 1s);
    expect(fed.events.empty() && fed.actions.empty(),
           "Start + A reaches neither the shell's buttons nor its actions");
    static_cast<void>(
        chords.feed({press(Button::A, false), press(Button::Start, false)}, start + 1s));
    fed = chords.feed({press(Button::Start)}, start + 2s);
    fed = chords.feed({press(Button::Start, false)}, start + 2s + 100ms);
    expect(fed.events.size() == 2 && fed.events[0].button == Button::Start,
           "a Start tap is still Start");
    static_cast<void>(chords.feed({press(Button::Start)}, start + 3s));
    expect(chords.longHeld(start + 3s + holdDelay) == Button::Start,
           "Start held long is reported, so its chords are listed");

    static_cast<void>(chords.feed({press(Button::Start, false)}, start + 4s));

    set.setGame({ChordMapping{PadChord{Button::L2, Button::Up}, Action::SaveState}});
    Event walk = press(Button::Up);
    walk.stick = true;
    fed = chords.feed({press(Button::L2), walk}, start + 5s);
    expect(fed.actions.empty() && fed.events.size() == 1 && fed.events[0].stick,
           "walking with the stick while L2 is held plays no L2 + Up");
    fed = chords.feed({press(Button::Up)}, start + 5s);
    expect(fed.actions == std::vector{Action::SaveState}, "the d-pad's Up plays it");

    set.setGame({});
    expect(set.triggers().chords.size() == 7 && set.on(Button::Start).empty(),
           "the game's chords go with it");
}

} // namespace

int main() try {
    promptsNameTheBoundKeys();
    shippedKeysAreUnchanged();
    aReleaseEndsWhatItsPressStarted();
    everyActionHasAHandlerNameAndKey();
    keysAreAddedAndRemoved();
    conflictsAreRefused();
    padChordsAreAddedAndRemoved();
    combosHaveNames();
    pasteIsCtrlVCommandVOrShiftInsert();
    chordsAreToldFromPresses();
    triggersAreTheBoundChords();
    guideIsATapOrAModifier();
    quickMenuHasItsDefaults();
    theChordButtonMovesTheGlobalChords();
    chordsOnAModifier();
    aHoldLetGoAloneIsTold();
    aLongHoldIsReportedUntilItEnds();
    gesturesHaveActions();
    aSecondTapIsTold();
    quickSettingsIsHeldOnceItIsDown();
    gameChordsJoinTheShells();
    std::printf("shortcuts: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
