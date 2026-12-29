#include "mapping_editor.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "gamepad/event.hpp"
#include "library/titles.hpp"
#include "lucent/log.h"
#include "mapping_binding.hpp"
#include "override_words.hpp"

namespace opensu::app {
namespace {

using gamepad::Button;
using Kind = settings::Layer::Kind;

constexpr std::string_view steamRow = "steam";
constexpr std::string_view buttonRow = "button.";
constexpr std::string_view addRow = "add";
constexpr std::string_view resetRow = "reset";
/// A Clear chip's id: `clear.<kind>`.
constexpr std::string_view clearRow = "clear.";
/// A panel row's id is its level's kind word, this, then what it sets: `game:chord.start.up`.
constexpr char levelMark = ':';
constexpr std::string_view withChordRow = "withChord";
constexpr std::string_view globalSetting = "mapping.global";
constexpr std::string_view emulatorsSetting = "mapping.emulators";
constexpr std::string_view emulatorSetting = "mapping.emulator.";
constexpr std::string_view steamSetting = "mapping.steamInput";
constexpr std::string_view mouseModeSetting = "mapping.mouseMode";
constexpr std::string_view guideChordsSetting = "mapping.guideChords";
constexpr std::string_view heldRow = "hold";
constexpr std::string_view chordButtonRow = "chordButton";
constexpr std::string_view gyroRow = "gyro";
constexpr std::string_view mousePresetRow = "mousePreset";
constexpr std::string_view listeningPrompt = "Hold a button, then press another";
constexpr std::string_view steamRefusal =
    "Steam Input has this game's controls. Turn it off here to map its buttons";

std::string chordId(const input::PadChord& chord) {
    return MappingBinding{chord}.id();
}

std::optional<input::PadChord> chordOfId(std::string_view id) {
    const std::optional<MappingBinding> binding = MappingBinding::named(id);
    return binding && binding->isChord()
               ? std::optional{std::get<input::PadChord>(binding->subject())}
               : std::nullopt;
}

/// What a button sending `output` does, after its name: "sends B".
std::string doing(const input::ButtonOutput& output) {
    if (std::holds_alternative<input::GyroMouse>(output)) {
        return "moves the mouse with the gyro while held";
    }
    if (const auto* click = std::get_if<input::MouseButton>(&output)) {
        return "presses the mouse's " + std::string{input::spelling(*click)} + " button";
    }
    if (std::holds_alternative<input::Action>(output)) {
        return "does " + input::describe(output);
    }
    return "sends " + input::describe(output);
}

std::string onOff(bool on) {
    return on ? "On" : "Off";
}

ui::MappingItem headingRow(std::string label) {
    ui::MappingItem heading;
    heading.heading = true;
    heading.label = std::move(label);
    return heading;
}

/// The word `level.<kind>` names a kind of level by.
std::string_view kindWord(Kind kind) {
    switch (kind) {
    case Kind::Global:
        return "global";
    case Kind::Libretro:
        return "libretro";
    case Kind::System:
        return "system";
    case Kind::Emulator:
        return "emulator";
    case Kind::Game:
        return "game";
    }
    return {};
}

} // namespace

MappingEditor::MappingEditor(ui::MappingPage& page, settings::MappingStore store,
                             audio::SdlSoundPlayer& sounds, const input::Shortcuts& shell,
                             ShortcutEditor& shellChords, Hooks hooks,
                             std::span<const gamepad::BackButton> back)
    : page_{page}, store_{std::move(store)}, sounds_{sounds}, shell_{shell},
      shellChords_{shellChords}, back_{back}, hooks_{std::move(hooks)}, scopes_{store_.load()},
      saved_{scopes_} {
}

library::KeptData MappingEditor::keptData() {
    return library::KeptData{[this](const std::string& id) {
                                 return scopes_.holdsGame(id);
                             },
                             [this](const std::string& from, const std::string& to) {
                                 scopes_.copyGame(from, to);
                                 save();
                             }};
}

void MappingEditor::openGame(const library::Game& game) {
    std::vector<settings::Layer> levels;
    // Mappings are kept per game, emulator, console and for all games; Libretro keeps none.
    for (settings::Layer& level : settings::layersOf(library::layerKeysOf(game))) {
        if (level.kind != Kind::Libretro) {
            levels.push_back(std::move(level));
        }
    }
    open(Target{std::move(levels), "Controls · " + game.title, 0,
                game.source == library::Source::Steam, false, library::playsStreamed(game)});
}

void MappingEditor::openEmulator(const std::string& id, const std::string& name) {
    open(Target{{settings::Layer{Kind::Emulator, id}, settings::Layer{}}, "Controls · " + name});
}

void MappingEditor::openGlobal() {
    open(Target{{settings::Layer{}}, "Button mapping"});
}

void MappingEditor::openGuideChords() {
    held_ = shell_.chordButton() == Button::None ? Button::Guide : shell_.chordButton();
    open(Target{{settings::Layer{}}, "Global chords", 0, false, true});
}

std::string MappingEditor::markOf(const settings::Layer& level) {
    return std::string{kindWord(level.kind)} + levelMark;
}

std::optional<std::size_t> MappingEditor::levelOf(std::string_view word) const {
    for (std::size_t at = 0; at < target_.levels.size(); ++at) {
        if (kindWord(target_.levels[at].kind) == word) {
            return at;
        }
    }
    return std::nullopt;
}

void MappingEditor::open(Target target) {
    target_ = std::move(target);
    picking_ = std::monostate{};
    pickingSteam_ = false;
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    // Only an Ally's pad has these two (`gamepad::allyBackButtons`).
    page_.drawOn(back_.size() == gamepad::allyBackButtons.size() ? ui::MappingPad::Handheld
                                                                 : ui::MappingPad::Gamepad);
    page_.open(target_.title, items(), note(), !target_.guideChords);
    showPanel();
}

void MappingEditor::close() {
    if (!page_.isOpen()) {
        return;
    }
    // input-sound.md 3.4 Close: the player dismisses a panel.
    sounds_.play(audio::Effect::Close);
    page_.close();
    target_ = {};
}

bool MappingEditor::steamInputHasIt() const {
    return page_.isOpen() && target_.levels.front().kind == Kind::Game &&
           scopes_.steamInput(target_.levels.front().id);
}

input::ButtonMap MappingEditor::shown() const {
    return scopes_.merged(inEffect());
}

std::string MappingEditor::note() const {
    if (target_.guideChords) {
        return "On in the menus and over every game; buttons and keys are sent to games only";
    }
    if (steamInputHasIt()) {
        return "Steam Input has this game, so no mapping applies. " OPENSU_DISPLAY_NAME
               "'s chords still work";
    }
    std::string text = "A on a button shows what it does at each level";
    if (target_.steamGame) {
        text += " · Steam may read the pad itself";
    }
    return text;
}

std::string MappingEditor::sourceLine(const std::string& what, const std::string& does,
                                      const std::optional<settings::Layer>& from) const {
    return what + " " + does + (from ? ", set for " + hooks_.levelName(*from) : std::string{});
}

std::vector<ui::MappingItem> MappingEditor::items() const {
    if (target_.guideChords) {
        return guideChordItems();
    }
    std::vector<ui::MappingItem> items;
    if (target_.levels.front().kind == Kind::Game) {
        const std::optional<bool> own = scopes_.steamInputOf(target_.levels.front().id);
        ui::MappingItem steam;
        steam.id = steamRow;
        steam.trailing = true;
        steam.label = "Steam Input";
        steam.value = own ? onOff(*own) : onOff(scopes_.steamInputGlobal()) + " (every game)";
        items.push_back(std::move(steam));
    }
    const std::span<const settings::Layer> every{target_.levels};
    const input::ButtonMap map = scopes_.merged(every);
    const bool mapped = !steamInputHasIt();
    std::vector<gamepad::BackButton> sources;
    sources.reserve(gamepad::padButtons.size() + back_.size());
    for (const Button button : gamepad::padButtons) {
        sources.push_back(gamepad::BackButton{button, {}});
    }
    sources.insert(sources.end(), back_.begin(), back_.end());
    for (const auto& [button, named] : sources) {
        const input::ButtonOutput output = map.output(button);
        const auto* buttons = std::get_if<input::PadOutput>(&output);
        const bool itself = output == input::ButtonOutput{input::PadOutput{button}};
        const std::string label = input::buttonLabel(button, back_);
        const std::string value =
            itself && !named.empty() ? std::string{named} : input::describe(output);
        const std::optional<settings::Layer> from = scopes_.sourceOf(every, button);
        const bool gyro = std::holds_alternative<input::GyroMouse>(output);
        const bool clicks = std::holds_alternative<input::MouseButton>(output);
        std::string source =
            sourceLine(label, itself ? std::string{"sends itself"} : doing(output), from) +
            (gyro ? gyroCaveat() : std::string{}) + (clicks ? mouseCaveat() : std::string{});
        // A stick shows on its click's chip while that sends itself.
        const std::optional<gamepad::Stick> stick = stickOf(button);
        const input::StickOutput mouse = stick ? map.stick(*stick) : input::StickOutput{};
        if (stick && mouse) {
            source += " · " +
                      sourceLine(input::stickLabel(*stick), "moves the mouse",
                                 scopes_.sourceOf(every, *stick)) +
                      mouseCaveat();
        }
        items.push_back(ui::MappingItem{std::string{buttonRow} + std::string{gamepad::name(button)},
                                        button,
                                        false,
                                        {std::string{input::glyphOf(button, back_)}},
                                        label,
                                        itself && mouse ? input::describe(*mouse) : value,
                                        buttons != nullptr && !(itself && (!named.empty() || mouse))
                                            ? glyphsOf(*buttons)
                                            : std::vector<std::string>{},
                                        !itself || mouse.has_value(),
                                        from.has_value() || mouse.has_value(),
                                        mapped ? std::move(source) : std::string{}});
    }
    if (const auto mice = map.gyroMice(); !mice.empty()) {
        ui::MappingItem speed;
        speed.id = gyroRow;
        speed.trailing = true;
        speed.label = speedTab;
        speed.value = std::to_string(gyroSpeed()) + "%";
        speed.source =
            mapped ? "How far the mouse moves for each turn of the controller" + gyroCaveat()
                   : std::string{};
        items.push_back(std::move(speed));
    }
    input::ButtonMap preset = map;
    preset.overlay(input::mouseGamePreset());
    if (preset != map && movesMouse()) {
        ui::MappingItem mouse;
        mouse.id = mousePresetRow;
        mouse.label = "Mouse game preset";
        mouse.source =
            mapped ? "Left stick moves the mouse, R1 clicks, L1 right-clicks" : std::string{};
        items.push_back(std::move(mouse));
    }
    for (const settings::Layer& level : target_.levels) {
        if (scopes_.at(level) != nullptr) {
            ui::MappingItem clear;
            clear.id = std::string{clearRow} + std::string{kindWord(level.kind)};
            clear.label = "Clear " + hooks_.levelName(level);
            items.push_back(std::move(clear));
        }
    }
    return items;
}

std::vector<ui::MappingItem> MappingEditor::guideChordItems() const {
    std::vector<ui::MappingItem> items;
    ui::MappingItem chordButton;
    chordButton.id = chordButtonRow;
    chordButton.label = "Chords";
    chordButton.value = shell_.chordButton() == Button::None
                            ? "None"
                            : input::buttonLabel(shell_.chordButton(), back_);
    items.push_back(std::move(chordButton));
    ui::MappingItem held;
    held.id = heldRow;
    held.label = "Hold";
    held.value = input::buttonLabel(held_, back_);
    items.push_back(std::move(held));
    std::vector<Button> buttons;
    buttons.reserve(gamepad::padButtons.size() + back_.size());
    buttons.insert(buttons.end(), gamepad::padButtons.begin(), gamepad::padButtons.end());
    for (const gamepad::BackButton& back : back_) {
        buttons.push_back(back.button);
    }
    for (const Button button : buttons) {
        const input::PadChord chord{held_, button};
        const std::optional<input::Action> does = shell_.actionFor(chord);
        const input::ChordOutput* sends = sentBy(chord);
        std::string value = does               ? std::string{input::label(*does)}
                            : sends != nullptr ? input::describe(*sends)
                                               : "Nothing";
        if (button == held_) {
            value = "Held";
        }
        items.push_back(ui::MappingItem{std::string{buttonRow} + std::string{gamepad::name(button)},
                                        button,
                                        false,
                                        {std::string{input::glyphOf(button, back_)}},
                                        input::buttonLabel(button, back_),
                                        std::move(value),
                                        {},
                                        (does || sends != nullptr) && button != held_});
    }
    const auto addChord = [&](const input::PadChord& chord, std::string value) {
        items.push_back(ui::MappingItem{chordId(chord),
                                        Button::None,
                                        false,
                                        {std::string{input::glyphOf(chord.modifier, back_)},
                                         std::string{input::glyphOf(chord.trigger, back_)}},
                                        input::describe(chord, back_),
                                        std::move(value),
                                        {},
                                        true});
    };
    for (const input::ChordBinding& binding : shell_.chords()) {
        if (binding.chord.modifier != held_) {
            addChord(binding.chord, std::string{input::label(binding.action)});
        }
    }
    if (const input::ButtonMap* every = scopes_.at(settings::Layer{})) {
        for (const input::ChordMapping& mapping : every->chords()) {
            if (mapping.chord.modifier != held_ && sentBy(mapping.chord) != nullptr) {
                addChord(mapping.chord, input::describe(mapping.output));
            }
        }
    }
    ui::MappingItem add;
    add.id = addRow;
    add.label = "+ Add chord";
    items.push_back(std::move(add));
    if (!shell_.overrides().pads.empty()) {
        ui::MappingItem reset;
        reset.id = resetRow;
        reset.trailing = true;
        reset.label = "Restore defaults";
        items.push_back(std::move(reset));
    }
    return items;
}

std::vector<MappingBinding> MappingEditor::bindingsOf(Button button) const {
    std::vector<MappingBinding> bindings{MappingBinding{button}};
    if (const std::optional<gamepad::Stick> stick = stickOf(button)) {
        bindings.emplace_back(*stick);
    }
    const auto addChords = [&](const input::ButtonMap& map) {
        for (const input::ChordMapping& mapping : map.chords()) {
            const MappingBinding chord{mapping.chord};
            const bool in = mapping.chord.modifier == button || mapping.chord.trigger == button;
            if (in && std::ranges::find(bindings, chord) == bindings.end()) {
                bindings.push_back(chord);
            }
        }
    };
    addChords(scopes_.merged(target_.levels));
    for (const settings::Layer& level : target_.levels) {
        if (const input::ButtonMap* lost = removed_.at(level)) {
            addChords(*lost);
        }
    }
    return bindings;
}

bool MappingEditor::canTurnOff(std::size_t at, const MappingBinding& binding) const {
    const std::span<const settings::Layer> levels{target_.levels};
    if (binding.idleIn(scopes_.merged(levels.subspan(at)))) {
        return false;
    }
    // A chord no level under this one has goes with its override.
    return !binding.isChord() || !binding.idleIn(scopes_.merged(levels.subspan(at + 1)));
}

std::vector<ui::MappingItem> MappingEditor::panelRows(Button button) const {
    if (steamInputHasIt()) {
        return {};
    }
    const std::vector<MappingBinding> bindings = bindingsOf(button);
    std::vector<ui::MappingItem> rows;
    for (std::size_t at = target_.levels.size(); at-- > 0;) {
        addLevelRows(rows, bindings, at);
    }
    addOverrideRows(rows, bindings);
    rows.push_back(headingRow("Add chord"));
    for (std::size_t at = target_.levels.size(); at-- > 0;) {
        ui::MappingItem with;
        with.id = markOf(target_.levels[at]) + std::string{withChordRow};
        with.label = hooks_.levelName(target_.levels[at]);
        with.adds = true;
        rows.push_back(std::move(with));
    }
    return rows;
}

void MappingEditor::addLevelRows(std::vector<ui::MappingItem>& rows,
                                 const std::vector<MappingBinding>& bindings,
                                 std::size_t at) const {
    const std::span<const settings::Layer> levels{target_.levels};
    const settings::Layer& level = levels[at];
    const bool lowest = at + 1 == levels.size();
    const input::ButtonMap map = scopes_.merged(levels.subspan(at));
    bool headed = false;
    for (const MappingBinding& binding : bindings) {
        const bool sets = binding.setIn(scopes_.at(level));
        if (!sets && (!lowest || binding.isChord())) {
            continue;
        }
        if (!std::exchange(headed, true)) {
            rows.push_back(headingRow(hooks_.levelName(level)));
        }
        std::optional<DecidedBy> over;
        for (const settings::Layer& above : levels.first(at)) {
            if (const input::ButtonMap* own = scopes_.at(above); binding.setIn(own)) {
                over = DecidedBy{hooks_.levelName(above), binding.valueIn(*own)};
                break;
            }
        }
        ui::MappingItem row = binding.rowIn(map, back_);
        row.id = markOf(level) + binding.id();
        row.own = sets;
        row.origin = levelLine(lowest, sets, over);
        row.removable = sets;
        row.turnsOff = canTurnOff(at, binding);
        rows.push_back(std::move(row));
        const auto* button = std::get_if<Button>(&binding.subject());
        const input::ButtonOutput output =
            button != nullptr ? map.output(*button) : input::ButtonOutput{};
        if (const auto* gyro = std::get_if<input::GyroMouse>(&output)) {
            ui::MappingItem speed;
            speed.id = markOf(level) + std::string{gyroRow};
            speed.label = speedTab;
            speed.value = std::to_string(gyro->speed) + "%";
            rows.push_back(std::move(speed));
        }
    }
}

void MappingEditor::addOverrideRows(std::vector<ui::MappingItem>& rows,
                                    const std::vector<MappingBinding>& bindings) const {
    const std::span<const settings::Layer> levels{target_.levels};
    bool headed = false;
    for (std::size_t at = levels.size(); at-- > 0;) {
        const settings::Layer& level = levels[at];
        const bool lowest = at + 1 == levels.size();
        const input::ButtonMap map = scopes_.merged(levels.subspan(at));
        const input::ButtonMap* lost = removed_.at(level);
        for (const MappingBinding& binding : bindings) {
            const bool back = binding.setIn(lost);
            // A chord starts from Add chord where the levels under have none, and all games' own
            // row stands above whether it is set or not.
            const bool offered = binding.isChord() ? back || !binding.idleIn(map) : !lowest;
            if (binding.setIn(scopes_.at(level)) || !offered) {
                continue;
            }
            if (!std::exchange(headed, true)) {
                rows.push_back(headingRow(std::string{addOverrideHeading}));
            }
            ui::MappingItem row = binding.rowIn(map, back_);
            row.id = markOf(level) + binding.id();
            row.label = hooks_.levelName(level);
            row.adds = true;
            row.origin = addLine(binding.valueIn(map),
                                 back ? std::optional{binding.valueIn(*lost)} : std::nullopt);
            row.turnsOff = canTurnOff(at, binding);
            rows.push_back(std::move(row));
        }
    }
}

void MappingEditor::showPanel() {
    const ui::MappingItem* focused = page_.focused();
    page_.showPanel(target_.guideChords || focused == nullptr || focused->button == Button::None
                        ? std::vector<ui::MappingItem>{}
                        : panelRows(focused->button));
}

void MappingEditor::show() {
    page_.refresh(items(), note());
    showPanel();
}

void MappingEditor::nextTab() {
    const auto tabs = static_cast<int>(page_.picker().tabs.size());
    if (page_.stepTab(1) || page_.stepTab(-tabs)) {
        // input-sound.md 3.4 Navigation: a focus move.
        sounds_.play(audio::Effect::Navigation);
    }
}

void MappingEditor::follow(ui::MappingPress pressed) {
    if (page_.mode() == ui::MappingMode::Board) {
        showPanel();
    }
    switch (pressed) {
    case ui::MappingPress::Accept:
        act(Button::A);
        break;
    case ui::MappingPress::Back:
        if (capturing()) {
            page_.back(note());
        } else {
            act(Button::B);
        }
        break;
    case ui::MappingPress::Remove:
        act(Button::X);
        break;
    case ui::MappingPress::TurnOff:
        act(Button::Y);
        break;
    case ui::MappingPress::Focused:
        // input-sound.md 3.4 Navigation: a focus move.
        sounds_.play(audio::Effect::Navigation);
        break;
    case ui::MappingPress::Nothing:
        break;
    }
}

void MappingEditor::act(Button button) {
    if (!page_.isOpen() || page_.mode() == ui::MappingMode::Listening) {
        return;
    }
    const bool picking = page_.mode() == ui::MappingMode::Picking;
    switch (button) {
    case Button::Up:
    case Button::Down:
    case Button::Left:
    case Button::Right:
        // input-sound.md 3.4 Navigation: a focus move.
        if (page_.move(button == Button::Up     ? ui::Direction::Up
                       : button == Button::Down ? ui::Direction::Down
                       : button == Button::Left ? ui::Direction::Left
                                                : ui::Direction::Right)) {
            sounds_.play(audio::Effect::Navigation);
            if (page_.mode() == ui::MappingMode::Board) {
                showPanel();
            }
        }
        break;
    case Button::L1:
    case Button::R1:
        // input-sound.md 3.4 Navigation: a focus move.
        if (picking && page_.stepTab(button == Button::L1 ? -1 : 1)) {
            sounds_.play(audio::Effect::Navigation);
        }
        break;
    case Button::A:
        if (picking) {
            choose();
        } else if (page_.mode() == ui::MappingMode::Panel) {
            runPanelRow();
        } else if (const ui::MappingItem* item = page_.focused()) {
            runItem(*item);
        }
        break;
    case Button::X:
        if (page_.mode() == ui::MappingMode::Panel) {
            removePanelRow();
        }
        break;
    case Button::Y:
        if (page_.mode() == ui::MappingMode::Panel) {
            turnOffPanelRow();
        }
        break;
    case Button::B:
        if (picking) {
            picking_ = std::monostate{};
            pickingSteam_ = false;
            offer_ = {};
            page_.back(note());
        } else if (page_.mode() == ui::MappingMode::Panel) {
            page_.closePanel();
        } else {
            close();
        }
        break;
    default:
        break;
    }
}

bool MappingEditor::runItem(std::string_view id, Button with) {
    if (!page_.isOpen() || page_.mode() == ui::MappingMode::Listening) {
        return false;
    }
    if (page_.mode() == ui::MappingMode::Picking) {
        picking_ = std::monostate{};
        pickingSteam_ = false;
        offer_ = {};
        page_.back(note());
    }
    if (id.find(levelMark) != std::string_view::npos) {
        // A panel row of the focused button.
        if (page_.mode() == ui::MappingMode::Board) {
            page_.openPanel();
        }
        if (page_.mode() != ui::MappingMode::Panel || !page_.focusPanelRow(id)) {
            return false;
        }
        act(with);
        return true;
    }
    if (!focusItem(id)) {
        return false;
    }
    runItem(*page_.focused());
    return true;
}

bool MappingEditor::focusItem(std::string_view id) {
    if (!page_.focusItem(id)) {
        return false;
    }
    page_.closePanel();
    showPanel();
    return true;
}

void MappingEditor::runItem(const ui::MappingItem& item) {
    if (target_.guideChords) {
        runGuideChordItem(item);
        return;
    }
    if (item.id == steamRow) {
        pickingSteam_ = true;
        const std::optional<bool> own = scopes_.steamInputOf(target_.levels.front().id);
        page_.pick(ui::MappingPick{
            {},
            "Steam Input",
            {ui::MappingChoice{
                 {}, "As every game (" + onOff(scopes_.steamInputGlobal()) + ")", 0, true},
             ui::MappingChoice{{}, "On"}, ui::MappingChoice{{}, "Off"}},
            !own   ? 0U
            : *own ? 1U
                   : 2U});
        return;
    }
    if (item.id.starts_with(clearRow)) {
        if (const std::optional<std::size_t> at =
                levelOf(std::string_view{item.id}.substr(clearRow.size()))) {
            target_.edited = *at;
            edit([](input::ButtonMap& map) -> std::string {
                map = {};
                return {};
            });
            show();
        }
        return;
    }
    if (steamInputHasIt()) {
        hooks_.say(std::string{steamRefusal}, true);
        return;
    }
    if (item.id == mousePresetRow) {
        target_.edited = 0;
        edit([](input::ButtonMap& map) -> std::string {
            map.overlay(input::mouseGamePreset());
            return {};
        });
        show();
    } else if (item.id == gyroRow) {
        // The speed is set at the most specific level, over every one under it.
        target_.edited = 0;
        pickGyroSpeed();
    } else if (item.id.starts_with(buttonRow)) {
        // On the level that decides what the button does.
        const auto deciding = std::ranges::find_if(
            target_.levels, [this, binding = MappingBinding{item.button}](const auto& level) {
                return binding.setIn(scopes_.at(level));
            });
        page_.openPanel(
            markOf(deciding == target_.levels.end() ? target_.levels.back() : *deciding) + item.id);
    }
}

std::optional<std::string_view> MappingEditor::editPanelRow() {
    const ui::MappingItem* row = page_.panelItem();
    if (row == nullptr) {
        return std::nullopt;
    }
    if (steamInputHasIt()) {
        hooks_.say(std::string{steamRefusal}, true);
        return std::nullopt;
    }
    const std::string_view id = row->id;
    const std::size_t mark = id.find(levelMark);
    const std::optional<std::size_t> at =
        mark == std::string_view::npos ? std::nullopt : levelOf(id.substr(0, mark));
    if (!at) {
        return std::nullopt;
    }
    target_.edited = *at;
    return id.substr(mark + 1);
}

void MappingEditor::runPanelRow() {
    const std::optional<std::string_view> what = editPanelRow();
    const ui::MappingItem* button = page_.focused();
    if (!what || button == nullptr || button->button == Button::None) {
        return;
    }
    if (*what == withChordRow) {
        capture_.beginWith(button->button);
        page_.listen("Press a button to chord with " + button->label + " for " +
                     hooks_.levelName(edited()));
        return;
    }
    if (*what == gyroRow) {
        pickGyroSpeed();
        return;
    }
    const std::optional<MappingBinding> binding = MappingBinding::named(*what);
    if (!binding) {
        return;
    }
    if (const input::ButtonMap* lost = removed_.at(edited());
        binding->setIn(lost) && !binding->setIn(scopes_.at(edited()))) {
        edit([&binding, back = *lost](input::ButtonMap& map) -> std::string {
            binding->copy(back, map);
            return {};
        });
        sounds_.play(audio::Effect::Navigation);
        show();
        return;
    }
    if (const auto* sent = std::get_if<Button>(&binding->subject())) {
        pickButton(*sent);
    } else if (const auto* stick = std::get_if<gamepad::Stick>(&binding->subject())) {
        pickStick(*stick);
    } else {
        pickChord(std::get<input::PadChord>(binding->subject()));
    }
}

void MappingEditor::removePanelRow() {
    changePanelRow(&ui::MappingItem::removable, &MappingBinding::clearIn);
}

void MappingEditor::turnOffPanelRow() {
    changePanelRow(&ui::MappingItem::turnsOff, &MappingBinding::turnOffIn);
}

void MappingEditor::changePanelRow(bool ui::MappingItem::* offered,
                                   void (MappingBinding::*change)(input::ButtonMap&) const) {
    const ui::MappingItem* row = page_.panelItem();
    if (row == nullptr || !(row->*offered)) {
        return;
    }
    const std::optional<std::string_view> what = editPanelRow();
    const std::optional<MappingBinding> binding =
        what ? MappingBinding::named(*what) : std::nullopt;
    if (!binding) {
        return;
    }
    edit([&](input::ButtonMap& map) -> std::string {
        ((*binding).*change)(map);
        return {};
    });
    sounds_.play(audio::Effect::Navigation);
    show();
}

int MappingEditor::gyroSpeed() const {
    const auto mice = shown().gyroMice();
    return mice.empty() ? input::GyroMouse{}.speed : mice.begin()->second.speed;
}

std::string MappingEditor::gyroCaveat() const {
    if (!hooks_.gyro || hooks_.gyro()) {
        return {};
    }
    return " · no controller connected has a gyro, so it moves nothing";
}

bool MappingEditor::movesMouse() const {
    return target_.streamed || !hooks_.mouse || hooks_.mouse();
}

std::string MappingEditor::mouseCaveat() const {
    if (movesMouse()) {
        return {};
    }
    return " · a game's mouse cannot be moved on this device, so it stays itself";
}

void MappingEditor::runGuideChordItem(const ui::MappingItem& item) {
    if (item.id == chordButtonRow) {
        picking_ = ChordButtonPick{};
        MappingOffer offer = MappingOffer::forChordButton(back_, shell_.machineChordButton());
        const Button button = shell_.chordButton();
        ui::MappingPick offered =
            offer.pick({}, "Chord button",
                       button == Button::None ? input::PadOutput{} : input::PadOutput{button});
        pick(std::move(offer), std::move(offered));
    } else if (item.id == heldRow) {
        picking_ = Held{};
        MappingOffer offer = MappingOffer::forHeld(back_, shell_.machineChordButton());
        ui::MappingPick offered = offer.pick({}, "Hold", input::PadOutput{held_});
        pick(std::move(offer), std::move(offered));
    } else if (item.id == resetRow) {
        shellChords_.resetChords();
        hooks_.changed();
        show();
    } else if (item.id == addRow) {
        capture_.begin();
        page_.listen(std::string{listeningPrompt});
    } else if (item.id.starts_with(buttonRow)) {
        const Button button =
            gamepad::buttonNamed(std::string_view{item.id}.substr(buttonRow.size()));
        if (button == held_) {
            hooks_.say(input::buttonLabel(button, back_) +
                           " is the button you're holding, so pick another one.",
                       true);
            return;
        }
        pickShellChord(input::PadChord{held_, button});
    } else if (const std::optional<input::PadChord> chord = chordOfId(item.id)) {
        pickShellChord(*chord);
    }
}

void MappingEditor::pickButton(Button button) {
    picking_ = button;
    const input::ButtonMap* own = scopes_.at(edited());
    MappingOffer offer = MappingOffer::forButton(own != nullptr && own->buttons().contains(button));
    ui::MappingPick offered =
        offer.pick({std::string{input::glyphOf(button, back_)}},
                   std::string{gamepad::spokenName(button)}, choiceOf(shown().output(button)));
    pick(std::move(offer), std::move(offered));
}

void MappingEditor::pickGyroSpeed() {
    picking_ = Speed{};
    MappingOffer offer = MappingOffer::forGyroSpeed();
    ui::MappingPick offered = offer.pick({}, std::string{speedTab}, SpeedChoice{gyroSpeed()});
    pick(std::move(offer), std::move(offered));
}

void MappingEditor::pickStick(gamepad::Stick stick) {
    picking_ = stick;
    const input::ButtonMap* own = scopes_.at(edited());
    MappingOffer offer = MappingOffer::forStick(own != nullptr && own->sticks().contains(stick));
    ui::MappingPick offered = offer.pick({stickGlyph(stick)}, input::stickLabel(stick),
                                         StickChoice{shown().stick(stick)});
    pick(std::move(offer), std::move(offered));
}

void MappingEditor::pickChord(const input::PadChord& chord) {
    const input::ButtonMap map = shown();
    const input::ChordOutput* does = map.chord(chord);
    std::optional<MappingChoiceValue> current;
    if (does != nullptr && input::removes(*does)) {
        current = OffChoice{};
    } else if (does != nullptr) {
        current = std::visit(
            [](const auto& value) {
                return MappingChoiceValue{value};
            },
            *does);
    }
    picking_ = chord;
    const input::ButtonMap* own = scopes_.at(edited());
    const input::ChordOutput* under =
        scopes_.merged(std::span{target_.levels}.subspan(target_.edited + 1)).chord(chord);
    MappingOffer offer = MappingOffer::forChord(own != nullptr && own->chord(chord) != nullptr,
                                                under != nullptr && !input::removes(*under));
    // A new chord opens on what a chord is most often for: openSU's actions.
    ui::MappingPick offered = offer.pick({std::string{input::glyphOf(chord.modifier, back_)},
                                          std::string{input::glyphOf(chord.trigger, back_)}},
                                         {}, current, systemTab);
    pick(std::move(offer), std::move(offered));
}

const input::ChordOutput* MappingEditor::sentBy(const input::PadChord& chord) const {
    const input::ButtonMap* every = scopes_.at(settings::Layer{});
    const input::ChordOutput* sends = every != nullptr ? every->chord(chord) : nullptr;
    // The shell's own chord is the one that plays where both have it.
    return sends == nullptr || input::removes(*sends) || shell_.actionFor(chord) ? nullptr : sends;
}

void MappingEditor::pickShellChord(const input::PadChord& chord) {
    std::optional<MappingChoiceValue> does;
    if (const std::optional<input::Action> action = shell_.actionFor(chord)) {
        does = *action;
    } else if (const input::ChordOutput* sends = sentBy(chord)) {
        does = std::visit(
            [](const auto& value) {
                return MappingChoiceValue{value};
            },
            *sends);
    }
    picking_ = chord;
    MappingOffer offer = MappingOffer::forShellChord(does.has_value());
    ui::MappingPick offered = offer.pick({std::string{input::glyphOf(chord.modifier, back_)},
                                          std::string{input::glyphOf(chord.trigger, back_)}},
                                         {}, does, systemTab);
    pick(std::move(offer), std::move(offered));
}

void MappingEditor::pick(MappingOffer offer, ui::MappingPick offered) {
    offer_ = std::move(offer);
    page_.pick(std::move(offered));
}

void MappingEditor::choose() {
    sounds_.play(audio::Effect::Navigation);
    const std::size_t at = page_.choice();
    const std::optional<MappingChoiceValue> choice = offer_.at(at);
    if (pickingSteam_) {
        pickingSteam_ = false;
        scopes_.setSteamInput(target_.levels.front().id, at == 0   ? std::nullopt
                                                         : at == 1 ? std::optional<bool>{true}
                                                                   : std::optional<bool>{false});
        save();
    } else if (choice && std::holds_alternative<Held>(picking_)) {
        if (const auto* buttons = std::get_if<input::PadOutput>(&*choice);
            buttons != nullptr && !buttons->empty()) {
            held_ = *buttons->begin();
        }
    } else if (choice && std::holds_alternative<ChordButtonPick>(picking_)) {
        if (const auto* buttons = std::get_if<input::PadOutput>(&*choice)) {
            shellChords_.setChordButton(buttons->empty() ? Button::None : *buttons->begin());
            held_ = shell_.chordButton() == Button::None ? held_ : shell_.chordButton();
            hooks_.changed();
        }
    } else if (const auto* button = std::get_if<Button>(&picking_); choice && button != nullptr) {
        edit([&](input::ButtonMap& map) -> std::string {
            if (std::holds_alternative<RemoveChoice>(*choice)) {
                map.clearButton(*button);
                return {};
            }
            if (const auto* combo = std::get_if<input::Combo>(&*choice)) {
                return map.setButton(*button, *combo);
            }
            if (const auto* buttons = std::get_if<input::PadOutput>(&*choice)) {
                return map.setButton(*button, *buttons);
            }
            if (std::holds_alternative<GyroChoice>(*choice)) {
                return map.setButton(*button, input::GyroMouse{gyroSpeed()});
            }
            if (const auto* click = std::get_if<input::MouseButton>(&*choice)) {
                return map.setButton(*button, *click);
            }
            if (const auto* action = std::get_if<input::Action>(&*choice)) {
                return map.setButton(*button, *action);
            }
            return "a button sends buttons or keys, is the mouse's or does an action";
        });
    } else if (const auto* stick = std::get_if<gamepad::Stick>(&picking_);
               choice && stick != nullptr) {
        edit([&](input::ButtonMap& map) -> std::string {
            if (const auto* does = std::get_if<StickChoice>(&*choice)) {
                return map.setStick(*stick, does->output);
            }
            map.clearStick(*stick);
            return {};
        });
    } else if (const auto* speed = choice ? std::get_if<SpeedChoice>(&*choice) : nullptr;
               speed != nullptr && std::holds_alternative<Speed>(picking_)) {
        // Every gyro mouse button the page shows takes the speed at the level edited.
        const auto mice = shown().gyroMice();
        edit([&](input::ButtonMap& map) -> std::string {
            for (const auto& mouse : mice) {
                if (std::string refused =
                        map.setButton(mouse.first, input::GyroMouse{speed->speed});
                    !refused.empty()) {
                    return refused;
                }
            }
            return {};
        });
    } else if (const auto* chord = std::get_if<input::PadChord>(&picking_);
               choice && chord != nullptr) {
        chooseFor(*chord, *choice);
    }
    picking_ = std::monostate{};
    offer_ = {};
    page_.back(note());
    show();
}

void MappingEditor::chooseGlobal(const input::PadChord& chord, const MappingChoiceValue& choice) {
    if (const auto* action = std::get_if<input::Action>(&choice)) {
        if (sentBy(chord) != nullptr) {
            edit([&chord](input::ButtonMap& map) -> std::string {
                map.removeChord(chord);
                return {};
            });
        }
        shellChords_.bindChord(chord, *action);
        hooks_.changed();
        return;
    }
    if (const std::optional<input::Action> does = shell_.actionFor(chord)) {
        shellChords_.removeChord(*does, chord);
    }
    chooseLevel(chord, choice);
}

void MappingEditor::chooseFor(const input::PadChord& chord, const MappingChoiceValue& choice) {
    if (target_.guideChords) {
        chooseGlobal(chord, choice);
    } else {
        chooseLevel(chord, choice);
    }
}

void MappingEditor::chooseLevel(const input::PadChord& chord, const MappingChoiceValue& choice) {
    edit([&](input::ButtonMap& map) -> std::string {
        if (std::holds_alternative<RemoveChoice>(choice)) {
            // The level's own goes, so the one under it applies again.
            map.removeChord(chord);
            return {};
        }
        if (std::holds_alternative<OffChoice>(choice)) {
            map.blockChord(chord);
            return {};
        }
        if (const auto* action = std::get_if<input::Action>(&choice)) {
            return map.setChord(chord, *action);
        }
        if (const auto* combo = std::get_if<input::Combo>(&choice)) {
            return map.setChord(chord, *combo);
        }
        if (const auto* click = std::get_if<input::MouseButton>(&choice)) {
            return map.setChord(chord, *click);
        }
        if (const auto* buttons = std::get_if<input::PadOutput>(&choice)) {
            return map.setChord(chord, *buttons);
        }
        return "a chord sends buttons or keys, clicks the mouse or does an action";
    });
}

void MappingEditor::capturePad(const std::vector<gamepad::Event>& events) {
    for (const gamepad::Event& event : events) {
        const std::optional<ChordCapture::Heard> heard = capture_.feed(event);
        if (!heard) {
            continue;
        }
        if (heard->cancelled) {
            page_.back(note());
            return;
        }
        const input::PadChord chord = heard->chord;
        if (target_.guideChords) {
            pickShellChord(chord);
            return;
        }
        if (!input::mappable(chord.modifier) || !input::mappable(chord.trigger)) {
            hooks_.say("The Guide button's chords belong to " OPENSU_DISPLAY_NAME
                       ", so hold another button.",
                       true);
            continue;
        }
        if (const std::optional<input::Action> shell = shell_.actionFor(chord)) {
            hooks_.say(input::describe(chord, back_) + " is already " +
                           std::string{input::label(*shell)},
                       true);
            continue;
        }
        pickChord(chord);
        return;
    }
}

void MappingEditor::edit(const std::function<std::string(input::ButtonMap&)>& change) {
    const input::ButtonMap* own = scopes_.at(edited());
    input::ButtonMap map = own != nullptr ? *own : input::ButtonMap{};
    if (const std::string refused = change(map); !refused.empty()) {
        hooks_.say(refused, true);
        return;
    }
    removed_.changed(edited(), own != nullptr ? *own : input::ButtonMap{}, map);
    if (map.empty()) {
        scopes_.clear(edited());
    } else {
        scopes_.set(edited(), std::move(map));
    }
    save();
}

void MappingEditor::save() {
    saved_.set(scopes_);
    std::string error;
    if (!store_.save(scopes_, error)) {
        lucent::error("settings", "cannot save {}: {}", store_.file().string(), error);
        hooks_.say("Couldn't save the mappings.", true);
    }
    hooks_.changed();
}

std::vector<ui::SettingsRow> MappingEditor::settingsRows() const {
    const std::vector<Emulator> emulators = hooks_.emulators();
    std::vector<ui::SettingsRow> rows;
    const library::Game* playing = hooks_.playing ? hooks_.playing() : nullptr;
    rows.push_back(ui::makeRow(std::string{globalSetting}, ui::RowKind::Action, "Button mapping",
                               playing != nullptr ? playing->title + "'s or every game's"
                                                  : "Every game's, unless it has its own",
                               scopes_.at(settings::Layer{}) != nullptr ? "Custom" : "None"));
    rows.push_back(ui::withIcon(
        ui::makePage(std::string{emulatorsSetting}, "Emulator mappings",
                     "Each emulator's, shared by its games",
                     emulators.empty() ? "No emulators" : std::to_string(emulators.size())),
        ui::Icon::QuickGamepad));
    rows.push_back(ui::makeToggle(std::string{steamSetting}, "Steam Input",
                                  "Steam maps every game's buttons", scopes_.steamInputGlobal()));
    if (hooks_.mouseMode && (!hooks_.mouse || hooks_.mouse())) {
        const std::optional<bool> on = hooks_.mouseMode();
        rows.push_back(
            ui::makeToggle(std::string{mouseModeSetting}, "Mouse mode",
                           on ? "Left stick moves the game's mouse, R1 clicks, L1 right-clicks"
                              : "For the game being played; none is",
                           on.value_or(false)));
    }
    return rows;
}

std::optional<ui::SettingsCategory> MappingEditor::settingsPage(std::string_view id) const {
    if (id != emulatorsSetting) {
        return std::nullopt;
    }
    ui::SettingsCategory page{std::string{id}, "Emulator mappings", {}};
    for (const Emulator& emulator : hooks_.emulators()) {
        page.rows.push_back(ui::makeRow(
            std::string{emulatorSetting} + emulator.id, ui::RowKind::Action, emulator.name,
            "Shared by the games it runs",
            scopes_.at(settings::Layer{Kind::Emulator, emulator.id}) != nullptr ? "Custom"
                                                                                : "None"));
    }
    if (page.rows.empty()) {
        page.rows.push_back(ui::makeRow(std::string{emulatorSetting}, ui::RowKind::Info,
                                        "No emulators", "Install one under Emulators", ""));
    }
    return page;
}

ui::SettingsRow MappingEditor::guideChordsRow() const {
    return ui::makeRow(std::string{guideChordsSetting}, ui::RowKind::Action, "Global chords",
                       "The chord button + a button, always on: in the menus and over a game",
                       std::to_string(shell_.chords().size()));
}

bool MappingEditor::owns(std::string_view id) {
    return id == globalSetting || id == emulatorsSetting || id.starts_with(emulatorSetting) ||
           id == steamSetting || id == mouseModeSetting || id == guideChordsSetting;
}

void MappingEditor::runSetting(const std::string& id, int step) {
    if (step != 0) {
        return;
    }
    if (id == globalSetting) {
        // In a game the row opens over the game's levels, so a change can go to the game, its
        // console, its emulator or every game.
        if (const library::Game* playing = hooks_.playing ? hooks_.playing() : nullptr) {
            openGame(*playing);
        } else {
            openGlobal();
        }
    } else if (id == guideChordsSetting) {
        openGuideChords();
    } else if (id.starts_with(emulatorSetting)) {
        const std::string_view key = std::string_view{id}.substr(emulatorSetting.size());
        for (const Emulator& emulator : hooks_.emulators()) {
            if (emulator.id == key) {
                openEmulator(emulator.id, emulator.name);
            }
        }
    } else if (id == steamSetting) {
        scopes_.setSteamInputGlobal(!scopes_.steamInputGlobal());
        save();
    } else if (id == mouseModeSetting && hooks_.mouseMode && hooks_.setMouseMode) {
        if (const std::optional<bool> on = hooks_.mouseMode()) {
            hooks_.setMouseMode(!*on);
        } else {
            hooks_.say("Start a game first: mouse mode is for the game being played.", true);
        }
    }
}

} // namespace opensu::app
