// shortcuts — the one table from key combinations, pad chords and pad gestures to the actions they
// perform.
// The shell reads its keys from it, the game-time key watcher asks it, the prompts name their caps
// from it, and the Settings screen remaps it. `Shortcuts` holds the defaults with the player's
// overrides on top; the overrides are what the settings file keeps.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gamepad/chord_gate.hpp"
#include "gamepad/event.hpp"
#include "gamepad/forward_map.hpp"
#include "key_names.hpp"

namespace opensu::input {

class KeySource;

/// What a shortcut does. Every action has a handler in the shell.
enum class Action : std::uint8_t {
    Up,
    Down,
    Left,
    Right,
    Confirm,
    Back,
    X,
    Y,
    Select,
    Start,
    L1,
    R1,
    Search,
    /// The Guide menu: the left menu, over a running game too.
    Guide,
    /// The Guide menu on Volume, over a running game too.
    QuickMenu,
    VolumeUp,
    VolumeDown,
    VolumeMute,
    /// The game actions, for a chord over a running game; save, load and reset need
    /// opensu-retro.
    CloseGame,
    SaveState,
    LoadState,
    ResetGame,
    /// Settings on the first of the connected devices' categories.
    Devices,
    /// The home screen.
    Home,
    /// The Downloads page.
    Downloads,
    /// The on-screen keyboard over the running game, typing into it.
    Keyboard,
    /// A Guide press for the running game, whose own menu opens on Guide; the pads send it.
    GuideToGame,
    /// Disconnects the controller it was played on, as its row on Settings › Devices › Controllers
    /// does.
    DisconnectController,
    BrightnessUp,
    BrightnessDown,
    /// The screen and the stick lights off until the next touch.
    ScreenOff,
    /// What is running: the games to switch between.
    NowPlaying,
    /// The running game's settings, over it.
    GameSettings,
    /// A picture of the screen, the game included.
    Screenshot,
    /// The picture to the next connected screen: from the TV to the built-in one and back.
    SwapScreens,
    /// The TV to the HDMI input this machine is in.
    ShowOnTv,
};

inline constexpr std::array allActions{
    Action::Up,           Action::Down,           Action::Left,        Action::Right,
    Action::Confirm,      Action::Back,           Action::X,           Action::Y,
    Action::Select,       Action::Start,          Action::L1,          Action::R1,
    Action::Search,       Action::Guide,          Action::QuickMenu,   Action::VolumeUp,
    Action::VolumeDown,   Action::VolumeMute,     Action::CloseGame,   Action::SaveState,
    Action::LoadState,    Action::ResetGame,      Action::Devices,     Action::Home,
    Action::Downloads,    Action::Keyboard,       Action::GuideToGame, Action::DisconnectController,
    Action::BrightnessUp, Action::BrightnessDown, Action::ScreenOff,   Action::NowPlaying,
    Action::GameSettings, Action::Screenshot,     Action::SwapScreens, Action::ShowOnTv};

/// The action's name in the Settings screen.
[[nodiscard]] std::string_view label(Action action) noexcept;
/// The action's spelling in the settings file.
[[nodiscard]] std::string_view spelling(Action action) noexcept;
[[nodiscard]] std::optional<Action> actionOf(std::string_view spelling) noexcept;
/// The pad button the action presses, for the actions that are a button.
[[nodiscard]] std::optional<gamepad::Button> buttonOf(Action action) noexcept;
/// Whether the action also works while a game has the keyboard, where only these are watched for.
[[nodiscard]] bool worksInGame(Action action) noexcept;
/// Whether a pad chord can be set for the action.
[[nodiscard]] bool takesPadChord(Action action) noexcept;

/// A pad button held while another is pressed. Any button can be the held one; a tap of it still
/// does what the button does (`gamepad::ChordGate`).
using PadChord = gamepad::Chord;

/// The back buttons by the names this machine's pads give them (`gamepad::allyBackButtons`).
using BackNames = std::span<const gamepad::BackButton>;

/// A button's name for the player: "A", "L2", "Select", a back button as `back` names it.
[[nodiscard]] std::string buttonLabel(gamepad::Button button,
                                      BackNames back = gamepad::namedBackButtons);
/// `L2 + Up`: a name for the chord.
[[nodiscard]] std::string describe(const PadChord& chord,
                                   BackNames back = gamepad::namedBackButtons);

/// An action and the pad chord that plays it.
struct ChordBinding {
    Action action;
    PadChord chord;

    bool operator==(const ChordBinding&) const = default;
};

/// A hold or a double press of Guide or a handheld's quick settings button (`PadGestures` tells
/// them). A hold is one let go with no chord played, or the one signal a pad gives for it.
enum class Gesture : std::uint8_t {
    HoldGuide,
    DoubleTapGuide,
    HoldQuickMenu,
    DoubleTapQuickMenu,
};

inline constexpr std::array allGestures{Gesture::HoldGuide, Gesture::DoubleTapGuide,
                                        Gesture::HoldQuickMenu, Gesture::DoubleTapQuickMenu};

/// The button `gesture` is made on.
[[nodiscard]] gamepad::Button buttonOf(Gesture gesture) noexcept;

/// The gesture's name in the Settings screen.
[[nodiscard]] std::string_view label(Gesture gesture) noexcept;
/// The gesture's spelling in the settings file.
[[nodiscard]] std::string_view spelling(Gesture gesture) noexcept;
[[nodiscard]] std::optional<Gesture> gestureSpelled(std::string_view spelling) noexcept;

/// One key binding.
struct KeyBinding {
    Action action;
    Combo combo;
};

/// The buttons the global chords may start from; `None` (no global chords) is offered beside them.
inline constexpr std::array chordButtonChoices{gamepad::Button::Guide,  gamepad::Button::QuickMenu,
                                               gamepad::Button::Select, gamepad::Button::Start,
                                               gamepad::Button::L3,     gamepad::Button::R3,
                                               gamepad::Button::L4,     gamepad::Button::R4,
                                               gamepad::Button::L5,     gamepad::Button::R5};

/// The player's changes to the defaults: an action's whole list of keys, and of pad chords, in
/// place of the shipped one; an empty list leaves it none. `chordButton` is the button the global
/// chords start from in place of the machine's, `None` for none. `gestures` are the actions in
/// place of the shipped ones, nothing for a gesture that does nothing.
struct ShortcutOverrides {
    std::map<Action, std::vector<Combo>> keys;
    std::map<Action, std::vector<PadChord>> pads;
    std::optional<gamepad::Button> chordButton;
    std::map<Gesture, std::optional<Action>> gestures{};

    bool operator==(const ShortcutOverrides&) const = default;
};

/// A shortcut key going down or up.
struct ActionEdge {
    Action action;
    bool pressed;
};

/// The keys down now and the action each one's press started.
using HeldKeys = std::map<int, Action>;

class Shortcuts {
  public:
    /// `machineChordButton` is where the shipped chords start unless the player picks another:
    /// Guide, or `QuickMenu` on a machine whose Guide reports no hold. Those on `QuickMenu` start
    /// from Guide as well, for the pads connected to that machine.
    explicit Shortcuts(ShortcutOverrides overrides = {},
                       gamepad::Button machineChordButton = gamepad::Button::Guide);

    [[nodiscard]] const ShortcutOverrides& overrides() const noexcept {
        return overrides_;
    }
    /// Every key binding, each action's first being the one its prompts show.
    [[nodiscard]] std::span<const KeyBinding> bindings() const noexcept {
        return bindings_;
    }
    /// The combination the action's prompts show: its first key.
    [[nodiscard]] std::optional<Combo> primary(Action action) const;
    /// The action's keys, the first being the one its prompts show.
    [[nodiscard]] std::vector<Combo> keysOf(Action action) const;
    /// The action's pad chords.
    [[nodiscard]] std::vector<PadChord> chordsOf(Action action) const;
    /// Every pad chord, in action order.
    [[nodiscard]] std::span<const ChordBinding> chords() const noexcept {
        return pads_;
    }
    /// The button the global chords start from; `None` when there are none.
    [[nodiscard]] gamepad::Button chordButton() const noexcept {
        return overrides_.chordButton.value_or(machineChordButton_);
    }
    /// The chord button this machine ships with.
    [[nodiscard]] gamepad::Button machineChordButton() const noexcept {
        return machineChordButton_;
    }
    /// Every chord held on `modifier`, in action order.
    [[nodiscard]] std::vector<ChordBinding> chordsOn(gamepad::Button modifier) const;

    /// The action a combination performs, or nothing.
    [[nodiscard]] std::optional<Action> actionFor(const Combo& combo) const;
    [[nodiscard]] std::optional<Action> actionFor(const PadChord& chord) const;
    [[nodiscard]] std::optional<Action> actionFor(Gesture gesture) const;

    /// The key edges the keys in `keys` made this frame. A key reports its edges like a pad's
    /// button, so a held arrow repeats on the pad's schedule. The modifiers down pick a key's
    /// action when it goes down; its release ends that action, whatever is down by then (`held`).
    [[nodiscard]] std::vector<ActionEdge> keyEdges(const KeySource& keys, HeldKeys& held) const;

    /// The cap a button's prompt shows (`Enter`, `Ctrl+F`), or nothing when no key reaches it.
    [[nodiscard]] std::optional<std::string> keyLabelFor(gamepad::Button button) const;
    /// The cap for a glyph key ("A", "LB"), or nothing when its button has no key.
    [[nodiscard]] std::optional<std::string> keyLabelForGlyph(std::string_view glyph) const;

    /// Adds `combo` to the action's keys. Empty when done or already there, else why it is
    /// refused: it is a modifier alone, or another action has it.
    [[nodiscard]] std::string addKey(Action action, const Combo& combo);
    void removeKey(Action action, const Combo& combo);
    /// Adds `chord` to the action's pad chords. Empty when done or already there, else why it is
    /// refused.
    [[nodiscard]] std::string addChord(Action action, const PadChord& chord);
    void removeChord(Action action, const PadChord& chord);
    /// Makes `button` the chord button: the shipped chords and the player's own on the old one
    /// move to it (`None` drops them). Empty when done, else why it is refused: not a
    /// `chordButtonChoices` button, or a moved chord would clash.
    [[nodiscard]] std::string setChordButton(gamepad::Button button);
    /// Makes `gesture` perform `action`, or nothing. Empty when done, else why it is refused.
    [[nodiscard]] std::string setGesture(Gesture gesture, std::optional<Action> action);
    /// Puts the action's keys back to the shipped ones.
    void resetKeys(Action action);
    /// Puts the action's pad chords back to the shipped ones.
    void resetChords(Action action);
    /// Puts every key back to the defaults, pad chords as they are.
    void resetKeys();
    /// Puts every pad chord back to the defaults, keys and gestures as they are.
    void resetChords();

  private:
    void build();
    /// The action's pad chords while the player has not changed them.
    [[nodiscard]] std::vector<PadChord> shippedChords(Action action) const;
    void setKeys(Action action, std::vector<Combo> combos);
    void setChords(Action action, std::vector<PadChord> chords);

    ShortcutOverrides overrides_;
    gamepad::Button machineChordButton_;
    std::vector<KeyBinding> bindings_;
    std::vector<ChordBinding> pads_;
};

/// The glyph key `ui::ButtonGlyphPainter` draws for a button: "A", "-" for Select, "+" for Start,
/// "LB", "LT", "UP", a back button as `back` names it, and the button's prompt for the rest.
[[nodiscard]] std::string_view glyphOf(gamepad::Button button,
                                       BackNames back = gamepad::namedBackButtons);
/// The button of a glyph key, or `None`.
[[nodiscard]] gamepad::Button buttonOfGlyph(std::string_view glyph);

} // namespace opensu::input
