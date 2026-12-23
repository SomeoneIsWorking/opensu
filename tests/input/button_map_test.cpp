// Button mappings: what a mapping takes, what the pads are given for it, and what applies to a
// game, button by button and chord by chord: its own, else its emulator's, else its system's, else
// the global one, none while Steam Input has it.
#include "input/button_map.hpp"

#include <array>
#include <cstdio>

#if defined(__linux__)
#include <linux/input-event-codes.h>
#endif

#include "check.hpp"
#include "input/mapping_scopes.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::input;
using opensu::gamepad::Button;
using opensu::gamepad::Chord;
using opensu::gamepad::Stick;
using opensu::settings::Layer;
using opensu::settings::LayerKeys;
using opensu::test::expect;
using Kind = Layer::Kind;

ButtonMap sending(Button from, PadOutput to) {
    ButtonMap map;
    expect(map.setButton(from, std::move(to)).empty(), "the button takes the output");
    return map;
}

void aMapTakesPadButtonsOnly() {
    ButtonMap map;
    expect(map.empty() && map.output(Button::A) == ButtonOutput{PadOutput{Button::A}},
           "a button with nothing set sends itself");
    expect(map.setButton(Button::A, PadOutput{Button::B}).empty() &&
               map.output(Button::A) == ButtonOutput{PadOutput{Button::B}},
           "A can send B");
    expect(map.setButton(Button::X, PadOutput{}).empty() &&
               map.output(Button::X) == ButtonOutput{PadOutput{}},
           "X can send nothing");
    expect(map.setButton(Button::A, PadOutput{Button::A}).empty() &&
               map.buttons().contains(Button::A),
           "sending itself is kept, over what a layer under it sets");
    map.clearButton(Button::A);
    expect(!map.buttons().contains(Button::A), "and cleared, the button is not set here");
    expect(!map.setButton(Button::Guide, PadOutput{Button::A}).empty(),
           "Guide is " OPENSU_DISPLAY_NAME "'s");
    expect(!map.setButton(Button::A, PadOutput{Button::Guide}).empty(),
           "and is never sent to a game");
    expect(!map.setChord(PadChord{Button::L1, Button::Guide}, PadOutput{Button::A}).empty() &&
               map.setChord(PadChord{Button::Guide, Button::X}, PadOutput{Button::A}).empty(),
           "a chord can be held on Guide, never end on it");
    map.removeChord(PadChord{Button::Guide, Button::X});
    expect(!map.setChord(PadChord{Button::L1, Button::L1}, PadOutput{Button::A}).empty(),
           "a chord needs two buttons");
    expect(!map.setChord(PadChord{Button::L1, Button::R1}, Action::Confirm).empty(),
           "a chord performs only an action a chord can");
    expect(
        map.setChord(PadChord{Button::L1, Button::R1}, Action::SaveState).empty() &&
            map.setChord(PadChord{Button::L1, Button::R1}, PadOutput{Button::Select, Button::Start})
                .empty() &&
            map.chords().size() == 1,
        "setting a chord again replaces what it does");
    expect(describe(map.chords().front().output) == "Select + Start" &&
               describe(PadOutput{}) == "Nothing" &&
               describe(ChordOutput{Action::LoadState}) == "Load state",
           "outputs have names");
    map.removeChord(PadChord{Button::L1, Button::R1});
    expect(map.chords().empty(), "a chord can be removed");
}

void aButtonOrChordCanSendAKey() {
    ButtonMap map;
    expect(map.setButton(Button::L4, Combo{keys::Escape}).empty() &&
               map.output(Button::L4) == ButtonOutput{Combo{keys::Escape}},
           "a back button can send Esc");
    expect(describe(map.output(Button::L4)) == "Esc key", "and is named for the key");
    expect(!map.setButton(Button::A, Combo{keys::LeftShift}).empty(),
           "a key that cannot be bound cannot be sent");
    expect(map.setChord(PadChord{Button::Select, Button::R1}, Combo{keys::S, true}).empty() &&
               describe(map.chords().front().output) == "Ctrl+S key",
           "a chord can press a key with Ctrl");
    expect(map.setButton(Button::R5, Combo{keys::F4, false, false, true}).empty() &&
               describe(map.output(Button::R5)) == "Alt+F4 key",
           "or a button a key with Alt");
#if defined(__linux__)
    const opensu::gamepad::ForwardMap forward = forwardMap(map, Shortcuts{});
    expect(forward.outputOf(Button::L4).empty() &&
               forward.keysOf(Button::L4) == std::vector<std::uint16_t>{KEY_ESC},
           "the pads press Esc for it and no pad button");
    expect(forward.chordKeys.at(Chord{Button::Select, Button::R1}) ==
               std::vector<std::uint16_t>{KEY_LEFTCTRL, KEY_S},
           "and Ctrl before S for the chord");
    expect(forward.keysOf(Button::R5) == std::vector<std::uint16_t>{KEY_LEFTALT, KEY_F4},
           "and Alt before F4 for the button");
#endif
}

void aButtonCanMakeTheGyroTheMouse() {
    ButtonMap map;
    expect(map.setButton(Button::R4, GyroMouse{}).empty() &&
               map.output(Button::R4) == ButtonOutput{GyroMouse{100}},
           "a back button can make the gyro the mouse while held, at 100% unless set");
    expect(describe(map.output(Button::R4)) == "Gyro mouse, 100%", "and is named for it");
    expect(map.setButton(Button::L4, GyroMouse{250}).empty() &&
               map.gyroMice() == std::map<Button, GyroMouse>{{Button::L4, GyroMouse{250}},
                                                             {Button::R4, GyroMouse{100}}},
           "each such button is found with its speed");
    expect(!map.setButton(Button::A, GyroMouse{0}).empty() &&
               !map.setButton(Button::A, GyroMouse{fastestMouse + 1}).empty(),
           "a speed outside its range is refused");
    const opensu::gamepad::ForwardMap forward = forwardMap(map, Shortcuts{});
    expect(forward.outputOf(Button::R4).empty() && forward.keysOf(Button::R4).empty(),
           "the pads send the game nothing for it: the shell moves the mouse");
    ButtonMap game;
    expect(game.setButton(Button::R4, PadOutput{Button::A}).empty(), "a game's own R4");
    ButtonMap under = map;
    under.overlay(game);
    expect(under.gyroMice() == std::map<Button, GyroMouse>{{Button::L4, GyroMouse{250}}},
           "a level over it takes the button back, button by button");
}

void aStickCanBeTheMouse() {
    ButtonMap map;
    expect(map.setStick(Stick::Left, StickMouse{150}).empty() &&
               map.stickMice() == std::map<Stick, StickMouse>{{Stick::Left, StickMouse{150}}} &&
               !map.empty(),
           "the left stick can be the mouse, with a speed");
    expect(describe(StickMouse{150}) == "Mouse, 150%", "and is named for it");
    expect(!map.setStick(Stick::Right, StickMouse{slowestMouse - 1}).empty() &&
               !map.sticks().contains(Stick::Right),
           "a speed outside its range is refused");
    expect(map.setButton(Button::R1, MouseButton::Left).empty() &&
               map.clicks() == std::map<Button, MouseButton>{{Button::R1, MouseButton::Left}} &&
               describe(map.output(Button::R1)) == "Left click",
           "a button can be a mouse button");
    expect(mouseButtonNamed("wheelUp") == MouseButton::WheelUp &&
               mouseButtonNamed(spelling(MouseButton::WheelDown)) == MouseButton::WheelDown &&
               wheelNotches(MouseButton::WheelDown) == -1 && wheelNotches(MouseButton::Left) == 0,
           "or a notch of the wheel");
    const opensu::gamepad::ForwardMap forward = forwardMap(map, Shortcuts{});
    expect(forward.stilled == std::set{Stick::Left} && forward.outputOf(Button::R1).empty(),
           "the game's pad gets neither the stick nor the button");

    const Layer emulator{Kind::Emulator, "mgba"};
    const Layer game{Kind::Game, "rom:/r/Kirby.gba"};
    MappingScopes scopes;
    scopes.set(emulator, map);
    ButtonMap own;
    expect(own.setStick(Stick::Left, std::nullopt).empty(), "a game's own left stick");
    scopes.set(game, own);
    const std::array levels{game, emulator};
    expect(
        !scopes.merged(levels).stick(Stick::Left) && scopes.merged(levels).clicks().size() == 1 &&
            scopes.sourceOf(levels, Stick::Left) == game && !scopes.sourceOf(levels, Stick::Right),
        "the game takes its stick back from the emulator, and only the stick");
    expect(map.setButton(Button::R4, GyroMouse{}).empty(), "a gyro mouse beside them");
    map.dropMouse();
    expect(map.stickMice().empty() && map.clicks().empty() && map.gyroMice().size() == 1,
           "without the mouse, stick and button are themselves and the gyro mouse stays");
}

void aButtonDoesAnAction() {
    ButtonMap map;
    expect(map.setButton(Button::R4, Action::QuickMenu).empty() &&
               map.setButton(Button::L4, Action::GuideToGame).empty() &&
               describe(map.output(Button::R4)) == "Quick settings",
           "a button can do an action, named for it");
    expect(!map.setButton(Button::R5, Action::Confirm).empty(),
           "but none that is a button of the shell's own");
    expect(map.actions() == std::map<Button, Action>{{Button::R4, Action::QuickMenu}},
           "the shell does the action over the game");
    const opensu::gamepad::ForwardMap forward = forwardMap(map, Shortcuts{});
    expect(forward.outputOf(Button::R4).empty() &&
               forward.outputOf(Button::L4) == PadOutput{Button::Guide},
           "the game gets nothing from it, and Guide from Guide to the game");
}

void thePadsGetButtonsAndPadChords() {
    Shortcuts shell;
    ButtonMap map = sending(Button::A, {Button::B});
    expect(map.setChord(PadChord{Button::Select, Button::R1}, Action::SaveState).empty() &&
               map.setChord(PadChord{Button::Select, Button::L1}, PadOutput{Button::Start}).empty(),
           "an action chord and a button chord");
    const opensu::gamepad::ForwardMap forward = forwardMap(map, shell);
    expect(forward.outputOf(Button::A) == std::set{Button::B} &&
               forward.outputOf(Button::Y) == std::set{Button::Y},
           "the pads send what the map says and the rest as it is");
    const Chord guideToGame{Button::Guide, Button::Y};
    expect(forward.chords.size() == 2 &&
               forward.chords.at(Chord{Button::Select, Button::L1}) == std::set{Button::Start},
           "only a chord that sends buttons is the pads' to play");
    expect(forward.chords.at(guideToGame) == std::set{Button::Guide},
           "Guide to the game is the pads' to play, as Guide");
    expect(shell.addChord(Action::Devices, PadChord{Button::Select, Button::L1}).empty() &&
               !forwardMap(map, shell).chords.contains(Chord{Button::Select, Button::L1}),
           "a chord the shell binds stays the shell's");
}

void theNearestScopeApplies() {
    MappingScopes scopes;
    const LayerKeys rom{"rom:/r/Kirby.gba", "gba", "mgba"};
    const LayerKeys other{"rom:/r/Metroid.gba", "gba", "mgba"};
    const LayerKeys gambatte{"rom:/r/Tetris.gb", "gb", "gambatte"};
    const LayerKeys native{"steam:620", "", ""};
    const std::vector<Layer> romLevels = opensu::settings::layersOf(rom);
    expect(scopes.resolve(rom).empty() && !scopes.sourceOf(romLevels, Button::A),
           "with nothing kept, nothing applies");

    scopes.set(Layer{}, sending(Button::A, {Button::B}));
    expect(scopes.resolve(native).output(Button::A) == ButtonOutput{PadOutput{Button::B}} &&
               scopes.resolve(rom).output(Button::A) == ButtonOutput{PadOutput{Button::B}},
           "the global mapping applies to native and emulated games alike");

    scopes.set(Layer{Kind::System, "gb"}, sending(Button::Y, {Button::X}));
    expect(scopes.resolve(gambatte).output(Button::Y) == ButtonOutput{PadOutput{Button::X}} &&
               scopes.resolve(gambatte).output(Button::A) == ButtonOutput{PadOutput{Button::B}} &&
               scopes.resolve(rom).output(Button::Y) == ButtonOutput{PadOutput{Button::Y}},
           "a system's button applies to that system's games alone, the global ones under it");

    scopes.set(Layer{Kind::Emulator, "mgba"}, sending(Button::X, {Button::Y}));
    expect(scopes.resolve(rom).output(Button::X) == ButtonOutput{PadOutput{Button::Y}} &&
               scopes.resolve(other).output(Button::X) == ButtonOutput{PadOutput{Button::Y}},
           "every game an emulator runs shares its mapping");
    expect(scopes.resolve(rom).output(Button::A) == ButtonOutput{PadOutput{Button::B}},
           "with the global one's buttons it does not set");

    ButtonMap game = sending(Button::L1, {Button::R1});
    expect(game.setButton(Button::A, PadOutput{Button::A}).empty(), "A sends itself in the game");
    scopes.set(Layer{Kind::Game, rom.game}, game);
    expect(scopes.resolve(rom).output(Button::L1) == ButtonOutput{PadOutput{Button::R1}} &&
               scopes.resolve(rom).output(Button::X) == ButtonOutput{PadOutput{Button::Y}} &&
               scopes.resolve(rom).output(Button::A) == ButtonOutput{PadOutput{Button::A}},
           "a game's own buttons go over its emulator's and the global ones, the rest inherited");
    expect(scopes.sourceOf(romLevels, Button::L1) == Layer{Kind::Game, rom.game} &&
               scopes.sourceOf(romLevels, Button::X) == Layer{Kind::Emulator, "mgba"} &&
               scopes.sourceOf(romLevels, Button::A) == Layer{Kind::Game, rom.game} &&
               scopes.sourceOf(std::span{romLevels}.subspan(1), Button::A) == Layer{},
           "each button's source is the nearest level that sets it");
    expect(scopes.resolve(other).output(Button::L1) == ButtonOutput{PadOutput{Button::L1}},
           "the other game of the emulator is not touched");

    ButtonMap chords;
    expect(chords.setChord(PadChord{Button::Select, Button::L1}, Action::SaveState).empty(),
           "a global chord");
    scopes.set(Layer{}, chords);
    expect(scopes.resolve(rom).chord(PadChord{Button::Select, Button::L1}) != nullptr,
           "a global chord reaches the game");
    ButtonMap off = game;
    off.blockChord(PadChord{Button::Select, Button::L1});
    scopes.set(Layer{Kind::Game, rom.game}, off);
    expect(scopes.resolve(rom).chord(PadChord{Button::Select, Button::L1}) == nullptr &&
               scopes.resolve(other).chord(PadChord{Button::Select, Button::L1}) != nullptr &&
               scopes.merged(romLevels).chord(PadChord{Button::Select, Button::L1}) != nullptr,
           "a game can take an inherited chord away, the editor still seeing it taken away");

    scopes.clear(Layer{Kind::Game, rom.game});
    expect(scopes.resolve(rom).output(Button::L1) == ButtonOutput{PadOutput{Button::L1}},
           "clearing the game's mapping gives it what is under it again");
}

void steamInputTakesTheGame() {
    MappingScopes scopes;
    const LayerKeys game{"steam:620", "", ""};
    scopes.set(Layer{}, sending(Button::A, {Button::B}));
    scopes.set(Layer{Kind::Game, game.game}, sending(Button::X, {Button::Y}));
    expect(!scopes.steamInput(game.game), "Steam Input is off unless chosen");
    scopes.setSteamInputGlobal(true);
    expect(scopes.steamInput(game.game) && scopes.resolve(game).empty(),
           "on for every game, no mapping applies, the game's own included");
    scopes.setSteamInput(game.game, false);
    expect(!scopes.steamInput(game.game) &&
               scopes.resolve(game).output(Button::X) == ButtonOutput{PadOutput{Button::Y}},
           "a game can turn it off for itself");
    scopes.setSteamInputGlobal(false);
    scopes.setSteamInput(game.game, true);
    expect(scopes.resolve(game).empty() && !scopes.steamInput("steam:400"),
           "or on for itself alone");
    scopes.setSteamInput(game.game, std::nullopt);
    expect(!scopes.steamInputOf(game.game) && !scopes.steamInput(game.game),
           "and back to the global choice");
    scopes.setSteamInput(game.game, true);
    expect(scopes.holdsGame(game.game) && !scopes.holdsGame("title:cove"),
           "a game holds what it keeps");
    scopes.copyGame(game.game, "title:cove");
    expect(scopes.steamInput("title:cove") &&
               scopes.maps().contains(Layer{Kind::Game, "title:cove"}) &&
               scopes.holdsGame(game.game),
           "and gives a copy of it, keeping its own");
}

} // namespace

int main() try {
    aMapTakesPadButtonsOnly();
    aButtonOrChordCanSendAKey();
    aButtonCanMakeTheGyroTheMouse();
    aStickCanBeTheMouse();
    aButtonDoesAnAction();
    thePadsGetButtonsAndPadChords();
    theNearestScopeApplies();
    steamInputTakesTheGame();
    std::printf("button_map: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
