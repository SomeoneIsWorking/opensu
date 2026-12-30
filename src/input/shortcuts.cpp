#include "shortcuts.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <type_traits>

#include "keyboard_bindings.hpp"

namespace opensu::input {
namespace {

using gamepad::Button;

struct ActionInfo {
    Action action;
    const char* spelling;
    const char* label;
    /// Presses this pad button in the shell.
    Button button;
    bool inGame;
    bool padChord;
};

constexpr std::array<ActionInfo, allActions.size()> infos{{
    {Action::Up, "up", "Up", Button::Up, false, false},
    {Action::Down, "down", "Down", Button::Down, false, false},
    {Action::Left, "left", "Left", Button::Left, false, false},
    {Action::Right, "right", "Right", Button::Right, false, false},
    {Action::Confirm, "confirm", "Confirm", Button::A, false, false},
    {Action::Back, "back", "Back", Button::B, true, false},
    {Action::X, "x", "Flat view", Button::X, false, false},
    {Action::Y, "y", "Search on Home", Button::Y, false, false},
    {Action::Select, "select", "Options", Button::Select, false, false},
    {Action::Start, "start", "Menu", Button::Start, false, false},
    {Action::L1, "l1", "Previous section", Button::L1, false, false},
    {Action::R1, "r1", "Next section", Button::R1, false, false},
    {Action::Search, "search", "Search", Button::Search, false, false},
    {Action::Guide, "guide", "Guide menu", Button::Guide, true, false},
    {Action::QuickMenu, "quickMenu", "Quick settings", Button::None, true, true},
    {Action::VolumeUp, "volumeUp", "Volume up", Button::None, true, true},
    {Action::VolumeDown, "volumeDown", "Volume down", Button::None, true, true},
    {Action::VolumeMute, "volumeMute", "Mute", Button::None, true, true},
    {Action::CloseGame, "closeGame", "Close game", Button::None, true, true},
    {Action::SaveState, "saveState", "Save state", Button::None, true, true},
    {Action::LoadState, "loadState", "Load state", Button::None, true, true},
    {Action::ResetGame, "resetGame", "Reset game", Button::None, true, true},
    {Action::Devices, "devices", "Wi-Fi and Bluetooth", Button::None, true, true},
    {Action::Home, "home", "Home", Button::None, true, true},
    {Action::Downloads, "downloads", "Downloads", Button::None, true, true},
    {Action::Keyboard, "keyboard", "Keyboard", Button::None, true, true},
    {Action::GuideToGame, "guideToGame", "Guide to the game", Button::None, true, true},
    {Action::DisconnectController, "disconnectController", "Disconnect controller", Button::None,
     true, true},
    {Action::BrightnessUp, "brightnessUp", "Brightness up", Button::None, true, true},
    {Action::BrightnessDown, "brightnessDown", "Brightness down", Button::None, true, true},
    {Action::ScreenOff, "screenOff", "Screen off", Button::None, true, true},
    {Action::NowPlaying, "nowPlaying", "Now playing", Button::None, true, true},
    {Action::GameSettings, "gameSettings", "Game settings", Button::None, true, true},
    {Action::Screenshot, "screenshot", "Screenshot", Button::None, true, true},
    {Action::SwapScreens, "swapScreens", "Swap screens", Button::None, true, true},
    {Action::ShowOnTv, "showOnTv", "TV to this device", Button::None, true, true},
}};

static_assert(std::ranges::all_of(allActions,
                                  [](Action action) {
                                      return infos[static_cast<std::size_t>(action)].action ==
                                             action;
                                  }),
              "infos is in the order of Action");

const ActionInfo& infoOf(Action action) noexcept {
    return infos[static_cast<std::size_t>(action)];
}

/// The shipped key bindings; an action's first entry is the one its prompts show.
constexpr std::array<KeyBinding, 28> defaultBindings{{
    {Action::Up, {keys::Up}},
    {Action::Down, {keys::Down}},
    {Action::Left, {keys::Left}},
    {Action::Right, {keys::Right}},
    {Action::Confirm, {keys::Enter}},
    {Action::Confirm, {keys::Space}},
    {Action::Back, {keys::Escape}},
    {Action::X, {keys::F}},
    {Action::Y, {keys::Y}},
    {Action::Select, {keys::Tab}},
    {Action::Start, {keys::E}},
    {Action::Start, {keys::Menu}},
    {Action::Start, {keys::F10, false, true}},
    // Letters first: on many layouts the bracket keys print something else.
    {Action::L1, {keys::Q}},
    {Action::L1, {keys::LeftBracket}},
    {Action::R1, {keys::R}},
    {Action::R1, {keys::RightBracket}},
    {Action::Search, {keys::S}},
    {Action::Search, {keys::Slash}},
    {Action::Search, {keys::F, true, false}},
    {Action::Guide, {keys::Tab, false, true}},
    {Action::QuickMenu, {keys::Tab, true, false}},
    {Action::VolumeUp, {keys::Up, true, false}},
    {Action::VolumeDown, {keys::Down, true, false}},
    {Action::VolumeMute, {keys::M, true, false}},
    // A handheld's or keyboard's own volume keys.
    {Action::VolumeUp, {keys::VolumeUp}},
    {Action::VolumeDown, {keys::VolumeDown}},
    {Action::VolumeMute, {keys::Mute}},
}};

struct DefaultPad {
    Action action;
    PadChord chord;
};

constexpr std::array<DefaultPad, 7> defaultPads{{
    {Action::QuickMenu, {Button::Guide, Button::A}},
    // Steam's own keyboard chord.
    {Action::Keyboard, {Button::Guide, Button::X}},
    {Action::VolumeUp, {Button::Guide, Button::Up}},
    {Action::VolumeDown, {Button::Guide, Button::Down}},
    {Action::VolumeMute, {Button::Guide, Button::Left}},
    {Action::GuideToGame, {Button::Guide, Button::Y}},
    {Action::SwapScreens, {Button::Guide, Button::Right}},
}};

struct GestureInfo {
    Gesture gesture;
    Button button;
    const char* spelling;
    const char* label;
    std::optional<Action> shipped;
};

constexpr std::array<GestureInfo, allGestures.size()> gestureInfos{{
    {Gesture::HoldGuide, Button::Guide, "holdGuide", "Hold Guide", std::nullopt},
    {Gesture::DoubleTapGuide, Button::Guide, "doubleTapGuide", "Double press Guide",
     Action::SwapScreens},
    {Gesture::HoldQuickMenu, Button::QuickMenu, "holdQuickMenu", "Hold quick settings",
     std::nullopt},
    {Gesture::DoubleTapQuickMenu, Button::QuickMenu, "doubleTapQuickMenu",
     "Double press quick settings", std::nullopt},
}};

static_assert(std::ranges::all_of(
                  allGestures,
                  [](Gesture gesture) {
                      return gestureInfos[static_cast<std::size_t>(gesture)].gesture == gesture;
                  }),
              "gestureInfos is in the order of Gesture");

const GestureInfo& infoOf(Gesture gesture) noexcept {
    return gestureInfos[static_cast<std::size_t>(gesture)];
}

/// `button`'s name in `back`, or empty when it is not a back button there.
std::string_view backName(Button button, BackNames back) {
    const auto named = std::ranges::find(back, button, &gamepad::BackButton::button);
    return named == back.end() ? std::string_view{} : named->name;
}

std::string capitalised(std::string_view word) {
    std::string out{word};
    if (!out.empty()) {
        out.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(out.front())));
    }
    return out;
}

} // namespace

std::string_view label(Action action) noexcept {
    return infoOf(action).label;
}

std::string_view spelling(Action action) noexcept {
    return infoOf(action).spelling;
}

std::optional<Action> actionOf(std::string_view text) noexcept {
    for (const ActionInfo& info : infos) {
        if (text == info.spelling) {
            return info.action;
        }
    }
    return std::nullopt;
}

std::optional<Button> buttonOf(Action action) noexcept {
    const Button button = infoOf(action).button;
    return button == Button::None ? std::nullopt : std::optional<Button>{button};
}

bool worksInGame(Action action) noexcept {
    return infoOf(action).inGame;
}

bool takesPadChord(Action action) noexcept {
    return infoOf(action).padChord;
}

Button buttonOf(Gesture gesture) noexcept {
    return infoOf(gesture).button;
}

std::string_view label(Gesture gesture) noexcept {
    return infoOf(gesture).label;
}

std::string_view spelling(Gesture gesture) noexcept {
    return infoOf(gesture).spelling;
}

std::optional<Gesture> gestureSpelled(std::string_view text) noexcept {
    const auto found = std::ranges::find(gestureInfos, text, &GestureInfo::spelling);
    return found == gestureInfos.end() ? std::nullopt : std::optional{found->gesture};
}

std::string buttonLabel(Button button, BackNames back) {
    if (button == Button::QuickMenu) {
        return "Quick settings";
    }
    const std::string_view named = backName(button, back);
    return named.empty() ? capitalised(gamepad::name(button)) : std::string{named};
}

std::string describe(const PadChord& chord, BackNames back) {
    return buttonLabel(chord.modifier, back) + " + " + buttonLabel(chord.trigger, back);
}

Shortcuts::Shortcuts(ShortcutOverrides overrides, Button machineChordButton)
    : overrides_{std::move(overrides)}, machineChordButton_{machineChordButton} {
    build();
}

std::string Shortcuts::setChordButton(Button button) {
    if (button != Button::None &&
        std::ranges::find(chordButtonChoices, button) == chordButtonChoices.end()) {
        return buttonLabel(button) + " cannot start the chords";
    }
    const Button old = chordButton();
    ShortcutOverrides next = overrides_;
    next.chordButton = button;
    for (auto& [action, chords] : next.pads) {
        if (button == Button::None) {
            std::erase_if(chords, [old](const PadChord& chord) {
                return chord.modifier == old;
            });
            continue;
        }
        for (PadChord& chord : chords) {
            if (chord.modifier == old) {
                chord.modifier = button;
            }
        }
    }
    const Shortcuts moved{std::move(next), machineChordButton_};
    for (auto binding = moved.pads_.begin(); binding != moved.pads_.end(); ++binding) {
        if (binding->chord.modifier == binding->chord.trigger) {
            return buttonLabel(button) + " is in " + std::string{label(binding->action)} +
                   "'s chord already";
        }
        const auto clash =
            std::find_if(std::next(binding), moved.pads_.end(), [&](const ChordBinding& other) {
                return other.chord == binding->chord && other.action != binding->action;
            });
        if (clash != moved.pads_.end()) {
            return describe(binding->chord) + " would be both " +
                   std::string{label(binding->action)} + " and " +
                   std::string{label(clash->action)};
        }
    }
    *this = moved;
    return {};
}

void Shortcuts::build() {
    bindings_.clear();
    // A key the player gave another action is theirs.
    const auto taken = [this](const Combo& combo) {
        return std::ranges::any_of(overrides_.keys, [&combo](const auto& own) {
            return std::ranges::find(own.second, combo) != own.second.end();
        });
    };
    for (const KeyBinding& shipped : defaultBindings) {
        if (!overrides_.keys.contains(shipped.action) && !taken(shipped.combo)) {
            bindings_.push_back(shipped);
        }
    }
    for (const auto& [action, combos] : overrides_.keys) {
        for (const Combo& combo : combos) {
            bindings_.push_back(KeyBinding{action, combo});
        }
    }
    pads_.clear();
    for (const Action action : allActions) {
        const auto own = overrides_.pads.find(action);
        if (own != overrides_.pads.end()) {
            for (const PadChord& chord : own->second) {
                pads_.push_back(ChordBinding{action, chord});
            }
            continue;
        }
        for (const PadChord& chord : shippedChords(action)) {
            pads_.push_back(ChordBinding{action, chord});
        }
    }
}

std::vector<PadChord> Shortcuts::shippedChords(Action action) const {
    const Button modifier = chordButton();
    std::vector<PadChord> chords;
    for (const DefaultPad& pad : defaultPads) {
        if (pad.action != action) {
            continue;
        }
        if (modifier != Button::None) {
            chords.push_back(PadChord{modifier, pad.chord.trigger});
        }
        // Only a handheld has quick settings: a pad connected to it starts them from Guide.
        if (modifier == Button::QuickMenu) {
            chords.push_back(PadChord{Button::Guide, pad.chord.trigger});
        }
    }
    return chords;
}

std::optional<Combo> Shortcuts::primary(Action action) const {
    const auto first = std::ranges::find(bindings_, action, &KeyBinding::action);
    return first == bindings_.end() ? std::nullopt : std::optional<Combo>{first->combo};
}

std::vector<Combo> Shortcuts::keysOf(Action action) const {
    std::vector<Combo> combos;
    for (const KeyBinding& binding : bindings_) {
        if (binding.action == action) {
            combos.push_back(binding.combo);
        }
    }
    return combos;
}

std::vector<PadChord> Shortcuts::chordsOf(Action action) const {
    std::vector<PadChord> chords;
    for (const ChordBinding& binding : pads_) {
        if (binding.action == action) {
            chords.push_back(binding.chord);
        }
    }
    return chords;
}

std::vector<ChordBinding> Shortcuts::chordsOn(Button modifier) const {
    std::vector<ChordBinding> chords;
    for (const ChordBinding& binding : pads_) {
        if (binding.chord.modifier == modifier) {
            chords.push_back(binding);
        }
    }
    return chords;
}

std::optional<Action> Shortcuts::actionFor(const Combo& combo) const {
    for (const KeyBinding& binding : bindings_) {
        if (binding.combo == combo) {
            return binding.action;
        }
    }
    return std::nullopt;
}

std::optional<Action> Shortcuts::actionFor(const PadChord& chord) const {
    for (const ChordBinding& binding : pads_) {
        if (binding.chord == chord) {
            return binding.action;
        }
    }
    return std::nullopt;
}

std::optional<Action> Shortcuts::actionFor(Gesture gesture) const {
    const auto own = overrides_.gestures.find(gesture);
    return own == overrides_.gestures.end() ? infoOf(gesture).shipped : own->second;
}

std::vector<ActionEdge> Shortcuts::keyEdges(const KeySource& keys, HeldKeys& held) const {
    std::vector<ActionEdge> edges;
    for (auto entry = held.begin(); entry != held.end();) {
        if (keys.released(entry->first)) {
            edges.push_back({entry->second, false});
            entry = held.erase(entry);
        } else {
            ++entry;
        }
    }
    const bool ctrl = keys.down(keys::LeftControl) || keys.down(keys::RightControl);
    const bool shift = keys.down(keys::LeftShift) || keys.down(keys::RightShift);
    for (const KeyBinding& binding : bindings_) {
        const int key = binding.combo.key;
        if (binding.combo.ctrl != ctrl || binding.combo.shift != shift || !keys.pressed(key)) {
            continue;
        }
        edges.push_back({binding.action, true});
        if (keys.down(key)) {
            held[key] = binding.action;
        } else {
            // Pressed and let go within one frame.
            edges.push_back({binding.action, false});
        }
    }
    return edges;
}

std::optional<std::string> Shortcuts::keyLabelFor(Button button) const {
    for (const KeyBinding& binding : bindings_) {
        if (buttonOf(binding.action) == button) {
            return describe(binding.combo);
        }
    }
    return std::nullopt;
}

std::optional<std::string> Shortcuts::keyLabelForGlyph(std::string_view glyph) const {
    const Button button = buttonOfGlyph(glyph);
    if (button == Button::None) {
        return std::nullopt;
    }
    return keyLabelFor(button);
}

void Shortcuts::setKeys(Action action, std::vector<Combo> combos) {
    std::vector<Combo> shipped;
    for (const KeyBinding& binding : defaultBindings) {
        if (binding.action == action) {
            shipped.push_back(binding.combo);
        }
    }
    if (combos == shipped) {
        overrides_.keys.erase(action);
    } else {
        overrides_.keys[action] = std::move(combos);
    }
    build();
}

void Shortcuts::setChords(Action action, std::vector<PadChord> chords) {
    if (chords == shippedChords(action)) {
        overrides_.pads.erase(action);
    } else {
        overrides_.pads[action] = std::move(chords);
    }
    build();
}

std::string Shortcuts::addKey(Action action, const Combo& combo) {
    if (modifierOf(combo.key) != Modifier::Neither || !keyName(combo.key)) {
        return "that key cannot be a shortcut";
    }
    if (const std::optional<Action> holder = actionFor(combo)) {
        return *holder == action ? std::string{}
                                 : describe(combo) + " is already " + std::string{label(*holder)};
    }
    std::vector<Combo> combos = keysOf(action);
    combos.push_back(combo);
    setKeys(action, std::move(combos));
    return {};
}

void Shortcuts::removeKey(Action action, const Combo& combo) {
    std::vector<Combo> combos = keysOf(action);
    std::erase(combos, combo);
    setKeys(action, std::move(combos));
}

std::string Shortcuts::addChord(Action action, const PadChord& chord) {
    if (!takesPadChord(action)) {
        return std::string{label(action)} + " has no pad chord";
    }
    if (chord.modifier == Button::None || chord.trigger == Button::None ||
        chord.trigger == chord.modifier) {
        return "hold a button and press another";
    }
    if (const std::optional<Action> holder = actionFor(chord)) {
        return *holder == action ? std::string{}
                                 : describe(chord) + " is already " + std::string{label(*holder)};
    }
    std::vector<PadChord> chords = chordsOf(action);
    chords.push_back(chord);
    setChords(action, std::move(chords));
    return {};
}

void Shortcuts::removeChord(Action action, const PadChord& chord) {
    std::vector<PadChord> chords = chordsOf(action);
    std::erase(chords, chord);
    setChords(action, std::move(chords));
}

std::string Shortcuts::setGesture(Gesture gesture, std::optional<Action> action) {
    if (action && !takesPadChord(*action)) {
        return std::string{label(*action)} + " has no pad gesture";
    }
    if (action == infoOf(gesture).shipped) {
        overrides_.gestures.erase(gesture);
    } else {
        overrides_.gestures[gesture] = action;
    }
    return {};
}

void Shortcuts::resetKeys(Action action) {
    overrides_.keys.erase(action);
    build();
}

void Shortcuts::resetChords(Action action) {
    overrides_.pads.erase(action);
    build();
}

void Shortcuts::resetKeys() {
    overrides_.keys.clear();
    build();
}

void Shortcuts::resetChords() {
    overrides_.pads.clear();
    build();
}

std::string_view glyphOf(Button button, BackNames back) {
    if (const std::string_view named = backName(button, back); !named.empty()) {
        return named;
    }
    switch (button) {
    case Button::Select:
        return "-";
    case Button::Start:
        return "+";
    default:
        return gamepad::prompt(button);
    }
}

Button buttonOfGlyph(std::string_view glyph) {
    using Value = std::underlying_type_t<Button>;
    for (auto value = static_cast<Value>(Button::A); value <= static_cast<Value>(Button::Search);
         ++value) {
        const auto button = static_cast<Button>(value);
        if (glyphOf(button) == glyph) {
            return button;
        }
    }
    return Button::None;
}

} // namespace opensu::input
