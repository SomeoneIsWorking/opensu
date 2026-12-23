#include "mapping_choices.hpp"

#include <algorithm>
#include <array>
#include <type_traits>
#include <utility>

namespace opensu::app {
namespace {

using gamepad::Button;
namespace keys = input::keys;

/// The pad buttons as the picker groups their tiles: face, shoulders, d-pad, sticks, Select and
/// Start.
constexpr std::array<std::pair<Button, std::size_t>, 16> buttonTiles{{
    {Button::A, 0},
    {Button::B, 0},
    {Button::X, 0},
    {Button::Y, 0},
    {Button::L2, 1},
    {Button::L1, 1},
    {Button::R1, 1},
    {Button::R2, 1},
    {Button::Up, 2},
    {Button::Down, 2},
    {Button::Left, 2},
    {Button::Right, 2},
    {Button::L3, 3},
    {Button::R3, 3},
    {Button::Select, 4},
    {Button::Start, 4},
}};
constexpr std::size_t buttonGroups = 5;
/// The keys a game's menus use most, offered before the other keys.
constexpr std::array firstKeys{keys::Escape, keys::Enter, keys::Space, keys::Tab,  keys::Backspace,
                               keys::Up,     keys::Down,  keys::Left,  keys::Right};
/// A label longer than this many letters takes a wide tile.
constexpr std::size_t longLabel = 14;
/// Remove's group, apart from every other tile's.
constexpr std::size_t removeGroup = 100;

/// The group of a keyboard tile for `key`: named keys, letters, digits, F-keys.
std::size_t keyGroup(int key) {
    if (key >= keys::A && key <= keys::Z) {
        return 1;
    }
    if (key >= keys::Zero && key <= keys::Nine) {
        return 2;
    }
    if (key >= keys::F1 && key <= keys::F12) {
        return 3;
    }
    return 0;
}

input::Combo ctrl(int key) {
    return input::Combo{key, true, false, false};
}

input::Combo alt(int key) {
    return input::Combo{key, false, false, true};
}

ui::MappingChoice tileOf(const MappingChoiceValue& value, std::size_t tab, std::size_t group,
                         input::BackNames back) {
    return std::visit(
        [tab, group, back](const auto& choice) {
            using Value = std::decay_t<decltype(choice)>;
            ui::MappingChoice tile;
            tile.group = group;
            tile.tab = tab;
            if constexpr (std::is_same_v<Value, RemoveChoice>) {
                tile.label = choice.override ? "Remove override" : "Remove";
                tile.wide = choice.override;
            } else if constexpr (std::is_same_v<Value, OffChoice>) {
                tile.label = "Off";
            } else if constexpr (std::is_same_v<Value, GyroChoice>) {
                tile.label = std::string{gyroTile};
                tile.wide = true;
            } else if constexpr (std::is_same_v<Value, SpeedChoice>) {
                tile.label = std::to_string(choice.speed) + "%";
            } else if constexpr (std::is_same_v<Value, StickChoice>) {
                tile.label =
                    choice.output ? input::describe(*choice.output) : std::string{stickTile};
                tile.wide = !choice.output;
            } else if constexpr (std::is_same_v<Value, input::Action>) {
                tile.label = std::string{input::label(choice)};
                tile.wide = tile.label.size() > longLabel;
            } else if constexpr (std::is_same_v<Value, input::Combo> ||
                                 std::is_same_v<Value, input::MouseButton>) {
                tile.label = input::describe(choice);
            } else {
                tile.glyphs = glyphsOf(choice, back);
                tile.label = input::describe(choice, back);
            }
            return tile;
        },
        value);
}

} // namespace

MappingChoiceValue choiceOf(const input::ButtonOutput& output) {
    if (std::holds_alternative<input::GyroMouse>(output)) {
        return GyroChoice{};
    }
    if (const auto* combo = std::get_if<input::Combo>(&output)) {
        return *combo;
    }
    if (const auto* click = std::get_if<input::MouseButton>(&output)) {
        return *click;
    }
    if (const auto* action = std::get_if<input::Action>(&output)) {
        return *action;
    }
    return std::get<input::PadOutput>(output);
}

std::vector<input::Combo> frequentShortcuts() {
    return {input::Combo{keys::Escape},
            input::Combo{keys::Enter},
            input::Combo{keys::Tab},
            input::Combo{keys::Space},
            alt(keys::Tab),
            alt(keys::F4),
            alt(keys::Enter),
            ctrl(keys::C),
            ctrl(keys::V),
            ctrl(keys::X),
            ctrl(keys::Z),
            ctrl(keys::Y),
            ctrl(keys::A),
            ctrl(keys::S)};
}

std::vector<std::string> glyphsOf(const input::PadOutput& output, input::BackNames back) {
    std::vector<Button> buttons{output.begin(), output.end()};
    std::ranges::stable_partition(buttons, [](Button button) {
        return button == Button::Select || button == Button::Start;
    });
    std::vector<std::string> glyphs;
    glyphs.reserve(buttons.size());
    for (const Button button : buttons) {
        glyphs.emplace_back(input::glyphOf(button, back));
    }
    return glyphs;
}

std::size_t MappingOffer::addTab(std::string_view name) {
    tabs_.emplace_back(name);
    return tabs_.size() - 1;
}

void MappingOffer::add(MappingChoiceValue value, std::size_t tab, std::size_t group) {
    tiles_.push_back(Tile{std::move(value), tab, group});
}

void MappingOffer::addButtons(std::size_t tab, std::size_t group) {
    for (const auto& [out, offset] : buttonTiles) {
        add(input::PadOutput{out}, tab, group + offset);
    }
}

void MappingOffer::addKeys(std::size_t tab) {
    for (const int key : firstKeys) {
        add(input::Combo{key}, tab, 0);
    }
    for (const int key : input::bindableKeys()) {
        if (std::ranges::find(firstKeys, key) == firstKeys.end()) {
            add(input::Combo{key}, tab, keyGroup(key));
        }
    }
}

void MappingOffer::addShortcuts(std::size_t tab) {
    for (const input::Combo& combo : frequentShortcuts()) {
        add(combo, tab, combo.alt ? 1 : (combo.ctrl ? 2 : 0));
    }
}

void MappingOffer::addClicks(std::size_t tab) {
    for (const input::MouseButton button : input::mouseButtons) {
        add(button, tab, 0);
    }
}

void MappingOffer::addActions(std::size_t tab) {
    for (const input::Action action : input::allActions) {
        if (input::takesPadChord(action)) {
            add(action, tab, 0);
        }
    }
}

MappingOffer MappingOffer::forButton(bool removable) {
    MappingOffer offer;
    const std::size_t pad = offer.addTab(controllerTab);
    offer.addButtons(pad, 0);
    offer.add(input::PadOutput{}, pad, buttonGroups);
    offer.add(input::PadOutput{Button::Select, Button::Start}, pad, buttonGroups);
    offer.addKeys(offer.addTab(keyboardTab));
    offer.addShortcuts(offer.addTab(shortcutsTab));
    const std::size_t mouse = offer.addTab(mouseTab);
    offer.addClicks(mouse);
    offer.add(GyroChoice{}, mouse, 1);
    offer.addActions(offer.addTab(systemTab));
    if (removable) {
        offer.add(RemoveChoice{}, ui::everyTab, removeGroup);
    }
    return offer;
}

MappingOffer MappingOffer::forStick(bool removable) {
    MappingOffer offer;
    const std::size_t tab = offer.addTab(stickTab);
    offer.add(StickChoice{}, tab, 0);
    for (const int speed : input::mouseSpeeds) {
        offer.add(StickChoice{input::StickMouse{speed}}, tab, 1);
    }
    if (removable) {
        offer.add(RemoveChoice{}, ui::everyTab, removeGroup);
    }
    return offer;
}

MappingOffer MappingOffer::forGyroSpeed() {
    MappingOffer offer;
    const std::size_t tab = offer.addTab(speedTab);
    for (const int speed : input::mouseSpeeds) {
        offer.add(SpeedChoice{speed}, tab, 0);
    }
    return offer;
}

MappingOffer MappingOffer::chordTargets() {
    MappingOffer offer;
    const std::size_t pad = offer.addTab(controllerTab);
    offer.addButtons(pad, 0);
    for (const auto& [out, group] : buttonTiles) {
        if (out != Button::Select) {
            offer.add(input::PadOutput{Button::Select, out}, pad, buttonGroups);
        }
    }
    offer.addKeys(offer.addTab(keyboardTab));
    offer.addShortcuts(offer.addTab(shortcutsTab));
    offer.addClicks(offer.addTab(mouseTab));
    offer.addActions(offer.addTab(systemTab));
    return offer;
}

MappingOffer MappingOffer::forChord(bool removable, bool offable) {
    MappingOffer offer = chordTargets();
    if (offable) {
        offer.add(OffChoice{}, ui::everyTab, removeGroup);
    }
    if (removable) {
        offer.add(RemoveChoice{}, ui::everyTab, removeGroup);
    }
    return offer;
}

MappingOffer MappingOffer::forShellChord(bool removable) {
    MappingOffer offer = chordTargets();
    if (removable) {
        offer.add(RemoveChoice{false}, ui::everyTab, removeGroup);
    }
    return offer;
}

MappingOffer MappingOffer::forGesture() {
    MappingOffer offer;
    const std::size_t tab = offer.addTab(systemTab);
    offer.addActions(tab);
    offer.add(input::PadOutput{}, tab, 1);
    return offer;
}

MappingOffer MappingOffer::forChordButton(input::BackNames back, Button machine) {
    MappingOffer offer;
    offer.back_ = back;
    const std::size_t pad = offer.addTab(controllerTab);
    offer.add(input::PadOutput{}, pad, 0);
    for (const Button button : input::chordButtonChoices) {
        if (button == Button::QuickMenu && machine != Button::QuickMenu) {
            continue;
        }
        const bool backButton = button == Button::L4 || button == Button::R4 ||
                                button == Button::L5 || button == Button::R5;
        if (backButton &&
            std::ranges::find(back, button, &gamepad::BackButton::button) == back.end()) {
            continue;
        }
        offer.add(input::PadOutput{button}, pad, backButton ? 2 : 1);
    }
    return offer;
}

MappingOffer MappingOffer::forHeld(input::BackNames back, Button machine) {
    MappingOffer offer;
    offer.back_ = back;
    const std::size_t pad = offer.addTab(controllerTab);
    offer.add(input::PadOutput{Button::Guide}, pad, 0);
    if (machine != Button::Guide) {
        offer.add(input::PadOutput{machine}, pad, 0);
    }
    std::vector<Button> buttons;
    buttons.reserve(gamepad::padButtons.size() + back.size());
    buttons.insert(buttons.end(), gamepad::padButtons.begin(), gamepad::padButtons.end());
    for (const gamepad::BackButton& named : back) {
        buttons.push_back(named.button);
    }
    for (const Button button : buttons) {
        const auto placed =
            std::ranges::find(buttonTiles, button, &std::pair<Button, std::size_t>::first);
        offer.add(input::PadOutput{button}, pad,
                  1 + (placed == buttonTiles.end() ? buttonGroups : placed->second));
    }
    return offer;
}

ui::MappingPick MappingOffer::pick(std::vector<std::string> source, std::string label,
                                   const std::optional<MappingChoiceValue>& current,
                                   std::string_view opening) const {
    ui::MappingPick offered{std::move(source), std::move(label), {}, 0, tabs_};
    const auto opened = std::ranges::find(tabs_, opening);
    std::optional<std::size_t> first;
    bool found = false;
    for (std::size_t i = 0; i < tiles_.size(); ++i) {
        const Tile& tile = tiles_[i];
        if (!found && current && tile.value == *current) {
            offered.current = i;
            found = true;
        }
        if (!first && opened != tabs_.end() &&
            tile.tab == static_cast<std::size_t>(opened - tabs_.begin())) {
            first = i;
        }
        offered.choices.push_back(tileOf(tile.value, tile.tab, tile.group, back_));
    }
    if (!found && first) {
        offered.current = *first;
    }
    offered.inForce = found;
    return offered;
}

std::optional<MappingChoiceValue> MappingOffer::at(std::size_t at) const {
    if (at >= tiles_.size()) {
        return std::nullopt;
    }
    return tiles_[at].value;
}

} // namespace opensu::app
