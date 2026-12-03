#include "shortcut_settings.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <utility>
#include <vector>

namespace paintedwall::app {
namespace {

using gamepad::Button;
using ui::RowKind;

constexpr std::string_view keyPrefix = "keys.";
constexpr std::string_view chordPrefix = "guideChord.";
constexpr std::string_view keysResetId = "shortcuts.reset";
constexpr std::string_view chordsResetId = "chords.reset";
constexpr std::string_view removeVerb = "remove.";

/// The buttons a named chord picks from.
constexpr std::array offeredButtons{
    Button::Guide, Button::A,  Button::B,    Button::X,    Button::Y,     Button::L1,
    Button::R1,    Button::L2, Button::R2,   Button::L3,   Button::R3,    Button::Select,
    Button::Start, Button::Up, Button::Down, Button::Left, Button::Right, Button::L4,
    Button::R4,    Button::L5, Button::R5};

constexpr input::PadChord firstDraft{Button::Guide, Button::A};

/// An action's row id: `prefix`, its spelling, then `verb` when there is one.
std::string rowId(std::string_view prefix, input::Action action, std::string_view verb = {}) {
    std::string id{prefix};
    id += input::spelling(action);
    if (!verb.empty()) {
        id += '.';
        id += verb;
    }
    return id;
}

/// The action and verb of a row id under `prefix`.
std::optional<std::pair<input::Action, std::string_view>> parsed(std::string_view id,
                                                                 std::string_view prefix) {
    if (!id.starts_with(prefix)) {
        return std::nullopt;
    }
    const std::string_view rest = id.substr(prefix.size());
    const std::size_t dot = rest.find('.');
    const std::optional<input::Action> action = input::actionOf(rest.substr(0, dot));
    if (!action) {
        return std::nullopt;
    }
    return std::pair{*action,
                     dot == std::string_view::npos ? std::string_view{} : rest.substr(dot + 1)};
}

/// Which entry a remove verb names.
std::optional<std::size_t> removedAt(std::string_view verb) {
    if (!verb.starts_with(removeVerb)) {
        return std::nullopt;
    }
    const std::string_view digits = verb.substr(removeVerb.size());
    std::size_t index{};
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), index);
    return error == std::errc{} && end == digits.data() + digits.size()
               ? std::optional<std::size_t>{index}
               : std::nullopt;
}

template <typename T, typename Describe>
std::string joined(const std::vector<T>& entries, Describe describe) {
    std::string text;
    for (const T& entry : entries) {
        text += (text.empty() ? "" : ", ") + describe(entry);
    }
    return text.empty() ? "None" : text;
}

std::string keysOf(const input::Shortcuts& shortcuts, input::Action action) {
    return joined(shortcuts.keysOf(action), [](const input::Combo& combo) {
        return input::describe(combo);
    });
}

std::string chordsOf(const input::Shortcuts& shortcuts, input::Action action) {
    return joined(shortcuts.chordsOf(action), [](const input::PadChord& chord) {
        return input::describe(chord);
    });
}

ui::Options buttonOptions(Button chosen) {
    ui::Options options;
    for (std::size_t i = 0; i < offeredButtons.size(); ++i) {
        options.labels.push_back(input::buttonLabel(offeredButtons[i]));
        if (offeredButtons[i] == chosen) {
            options.chosen = i;
        }
    }
    return options;
}

/// A row removing `what` from `action`'s, asked first.
ui::SettingsRow removeRow(std::string id, input::Action action, const std::string& what,
                          std::string note) {
    ui::SettingsRow row = ui::makeRow(std::move(id), RowKind::Action, what, std::move(note), "");
    row.confirm = what + " no longer does " + std::string{input::label(action)} + ".";
    row.confirmVerb = "Remove";
    return row;
}

} // namespace

std::optional<ui::SettingsCategory> ShortcutSettings::page(const std::string& id) const {
    if (id == keysPageId) {
        return keysPage();
    }
    if (id == chordsPageId) {
        return chordsPage();
    }
    if (const auto key = parsed(id, keyPrefix);
        key && key->second.empty() && !input::takesPadChord(key->first)) {
        return keyPage(key->first);
    }
    if (const auto chord = parsed(id, chordPrefix);
        chord && chord->second.empty() && input::takesPadChord(chord->first)) {
        return chordPage(chord->first);
    }
    return std::nullopt;
}

bool ShortcutSettings::owns(const std::string& id) {
    return id.starts_with(keyPrefix) || id.starts_with(chordPrefix) || id == keysResetId ||
           id == chordsResetId;
}

ui::SettingsCategory ShortcutSettings::keysPage() const {
    ui::SettingsCategory page{std::string{keysPageId}, "Shortcuts", {}};
    for (const input::Action action : input::allActions) {
        if (!input::takesPadChord(action)) {
            page.rows.push_back(ui::makePage(rowId(keyPrefix, action),
                                             std::string{input::label(action)}, "",
                                             keysOf(shortcuts_, action)));
        }
    }
    ui::SettingsRow reset =
        ui::makeRow(std::string{keysResetId}, RowKind::Action, "Restore default shortcuts",
                    "Every key back to how it shipped; Guide chords stay", "");
    reset.confirm = "Every key goes back to how it shipped.";
    page.rows.push_back(std::move(reset));
    return page;
}

ui::SettingsCategory ShortcutSettings::chordsPage() const {
    ui::SettingsCategory page{std::string{chordsPageId}, "Guide chords", {}};
    for (const input::Action action : input::allActions) {
        if (input::takesPadChord(action)) {
            page.rows.push_back(
                ui::makePage(rowId(chordPrefix, action), std::string{input::label(action)},
                             "Keys: " + keysOf(shortcuts_, action), chordsOf(shortcuts_, action)));
        }
    }
    page.rows.push_back(ui::makeRow(std::string{chordsResetId}, RowKind::Action,
                                    "Restore default chords",
                                    "Every pad chord back to how it shipped; keys stay", ""));
    return page;
}

ui::SettingsCategory ShortcutSettings::keyPage(input::Action action) const {
    ui::SettingsCategory page{rowId(keyPrefix, action), std::string{input::label(action)}, {}};
    addKeyRows(page, action);
    return page;
}

void ShortcutSettings::addKeyRows(ui::SettingsCategory& page, input::Action action) const {
    const std::vector<input::Combo> combos = shortcuts_.keysOf(action);
    for (std::size_t i = 0; i < combos.size(); ++i) {
        page.rows.push_back(removeRow(
            rowId(keyPrefix, action, std::string{removeVerb} + std::to_string(i)), action,
            input::describe(combos[i]), i == 0 && combos.size() > 1 ? "The one prompts show" : ""));
    }
    if (combos.empty()) {
        page.rows.push_back(ui::makeRow({}, RowKind::Info, "No keys", "", ""));
    }
    const bool listening =
        editor_.target() == action && editor_.listening() == ShortcutEditor::Listen::Key;
    page.rows.push_back(ui::makeRow(rowId(keyPrefix, action, "add"), RowKind::Action, "Add a key",
                                    listening ? "Esc or B cancels"
                                              : "Press it with Ctrl or Shift for a combination",
                                    listening ? "Press the new key" : ""));
    page.rows.push_back(ui::makeRow(rowId(keyPrefix, action, "reset"), RowKind::Action,
                                    "Restore its keys", "The keys it shipped with", ""));
}

ui::SettingsCategory ShortcutSettings::chordPage(input::Action action) const {
    ui::SettingsCategory page{rowId(chordPrefix, action), std::string{input::label(action)}, {}};
    const std::vector<input::PadChord> chords = shortcuts_.chordsOf(action);
    for (std::size_t i = 0; i < chords.size(); ++i) {
        page.rows.push_back(
            removeRow(rowId(chordPrefix, action, std::string{removeVerb} + std::to_string(i)),
                      action, input::describe(chords[i]), ""));
    }
    if (chords.empty()) {
        page.rows.push_back(ui::makeRow({}, RowKind::Info, "No chords", "", ""));
    }
    const bool listening =
        editor_.target() == action && editor_.listening() == ShortcutEditor::Listen::Chord;
    page.rows.push_back(ui::makeRow(rowId(chordPrefix, action, "listen"), RowKind::Action,
                                    "Add by pressing",
                                    listening ? std::string{ShortcutEditor::listeningNote}
                                              : "Hold any button and press another",
                                    listening ? "Hold a button and press another" : ""));
    page.rows.push_back(ui::makeHeading("Add by naming the buttons"));
    const input::PadChord named = draft(action);
    page.rows.push_back(ui::makeChoice(rowId(chordPrefix, action, "hold"), "Hold",
                                       "The button held down", buttonOptions(named.modifier)));
    page.rows.push_back(ui::makeChoice(rowId(chordPrefix, action, "press"), "Then press",
                                       "The button pressed while it is held",
                                       buttonOptions(named.trigger)));
    page.rows.push_back(ui::makeRow(rowId(chordPrefix, action, "add"), RowKind::Action,
                                    "Add " + input::describe(named), "", ""));
    page.rows.push_back(ui::makeRow(rowId(chordPrefix, action, "reset"), RowKind::Action,
                                    "Restore its chords", "The chords it shipped with", ""));
    page.rows.push_back(ui::makeHeading("Keys"));
    addKeyRows(page, action);
    return page;
}

input::PadChord ShortcutSettings::draft(input::Action action) const {
    const auto found = drafts_.find(action);
    return found == drafts_.end() ? firstDraft : found->second;
}

void ShortcutSettings::run(const std::string& id, int step) {
    if (id == keysResetId) {
        editor_.resetKeys();
    } else if (id == chordsResetId) {
        editor_.resetChords();
    } else if (const auto key = parsed(id, keyPrefix)) {
        runKey(key->first, key->second);
    } else if (const auto chord = parsed(id, chordPrefix)) {
        runChord(chord->first, chord->second, step);
    }
}

void ShortcutSettings::runKey(input::Action action, std::string_view verb) {
    const std::vector<input::Combo> combos = shortcuts_.keysOf(action);
    if (verb == "add") {
        editor_.begin(action, ShortcutEditor::Listen::Key);
    } else if (verb == "reset") {
        editor_.resetKeys(action);
    } else if (const std::optional<std::size_t> at = removedAt(verb); at && *at < combos.size()) {
        editor_.removeKey(action, combos[*at]);
    }
}

void ShortcutSettings::runChord(input::Action action, std::string_view verb, int step) {
    const std::vector<input::PadChord> chords = shortcuts_.chordsOf(action);
    const std::vector<Button> offered{offeredButtons.begin(), offeredButtons.end()};
    input::PadChord named = draft(action);
    if (verb == "listen") {
        editor_.begin(action, ShortcutEditor::Listen::Chord);
    } else if (verb == "hold") {
        named.modifier = ui::stepped(offered, named.modifier, step);
        drafts_[action] = named;
    } else if (verb == "press") {
        named.trigger = ui::stepped(offered, named.trigger, step);
        drafts_[action] = named;
    } else if (verb == "add") {
        editor_.addChord(action, named);
    } else if (verb == "reset") {
        editor_.resetChords(action);
    } else if (const std::optional<std::size_t> at = removedAt(verb); at && *at < chords.size()) {
        editor_.removeChord(action, chords[*at]);
    }
}

} // namespace paintedwall::app
