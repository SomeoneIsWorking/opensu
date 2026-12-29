#include "shortcut_settings.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <iterator>
#include <utility>
#include <vector>

namespace opensu::app {
namespace {

using ui::RowKind;

constexpr std::string_view keyPrefix = "keys.";
constexpr std::string_view gesturePrefix = "gesture.";
constexpr std::string_view keysResetId = "shortcuts.reset";
constexpr std::string_view removeVerb = "remove.";

/// What a gesture can do: nothing, then every action a chord takes.
std::vector<std::optional<input::Action>> gestureActions() {
    std::vector<std::optional<input::Action>> offered{std::nullopt};
    std::ranges::copy_if(input::allActions, std::back_inserter(offered), input::takesPadChord);
    return offered;
}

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
    if (const auto key = parsed(id, keyPrefix); key && key->second.empty()) {
        return keyPage(key->first);
    }
    return std::nullopt;
}

bool ShortcutSettings::owns(const std::string& id) {
    return id.starts_with(gesturePrefix) || id.starts_with(keyPrefix) || id == keysResetId;
}

std::vector<ui::SettingsRow> ShortcutSettings::buttonRows() const {
    const bool quickSettings = shortcuts_.machineChordButton() == gamepad::Button::QuickMenu;
    std::vector<ui::SettingsRow> rows{
        ui::makeHeading(quickSettings ? "Guide and quick settings buttons" : "Guide button")};
    const std::vector<std::optional<input::Action>> offered = gestureActions();
    for (const input::Gesture gesture : input::allGestures) {
        if (input::buttonOf(gesture) == gamepad::Button::QuickMenu && !quickSettings) {
            continue;
        }
        ui::Options options;
        for (const std::optional<input::Action>& action : offered) {
            options.labels.emplace_back(action ? input::label(*action) : "Nothing");
        }
        options.chosen = static_cast<std::size_t>(
            std::ranges::find(offered, shortcuts_.actionFor(gesture)) - offered.begin());
        const bool hold =
            gesture == input::Gesture::HoldGuide || gesture == input::Gesture::HoldQuickMenu;
        rows.push_back(
            ui::makeChoice(std::string{gesturePrefix} + std::string{input::spelling(gesture)},
                           std::string{input::label(gesture)},
                           hold ? "Held and let go with no other button; chords on it still work"
                                : "Pressed twice quickly, in the menus and over a game",
                           std::move(options)));
    }
    return rows;
}

ui::SettingsCategory ShortcutSettings::keysPage() const {
    ui::SettingsCategory page{std::string{keysPageId}, "Shortcuts", {}};
    for (const input::Action action : input::allActions) {
        page.rows.push_back(ui::makePage(
            rowId(keyPrefix, action), std::string{input::label(action)},
            input::takesPadChord(action) ? "Over a game too" : "", keysOf(shortcuts_, action)));
    }
    ui::SettingsRow reset =
        ui::makeRow(std::string{keysResetId}, RowKind::Action, "Restore default shortcuts",
                    "Every key back to how it shipped, and Guide chords stay", "");
    reset.confirm = "Every key goes back to how it shipped.";
    page.rows.push_back(std::move(reset));
    return page;
}

ui::SettingsCategory ShortcutSettings::keyPage(input::Action action) const {
    ui::SettingsCategory page{rowId(keyPrefix, action), std::string{input::label(action)}, {}};
    const std::vector<input::Combo> combos = shortcuts_.keysOf(action);
    for (std::size_t i = 0; i < combos.size(); ++i) {
        page.rows.push_back(removeRow(
            rowId(keyPrefix, action, std::string{removeVerb} + std::to_string(i)), action,
            input::describe(combos[i]), i == 0 && combos.size() > 1 ? "The one prompts show" : ""));
    }
    if (combos.empty()) {
        page.rows.push_back(ui::makeRow({}, RowKind::Info, "No keys", "", ""));
    }
    const bool listening = editor_.target().get() == action;
    page.rows.push_back(ui::makeRow(rowId(keyPrefix, action, "add"), RowKind::Action, "Add a key",
                                    listening ? "Esc or B cancels"
                                              : "Press it with Ctrl or Shift for a combination",
                                    listening ? "Press the new key" : ""));
    page.rows.push_back(ui::makeRow(rowId(keyPrefix, action, "reset"), RowKind::Action,
                                    "Restore its keys", "The keys it shipped with", ""));
    return page;
}

void ShortcutSettings::run(const std::string& id, int step) {
    if (id.starts_with(gesturePrefix)) {
        if (const std::optional<input::Gesture> gesture =
                input::gestureSpelled(std::string_view{id}.substr(gesturePrefix.size()))) {
            editor_.setGesture(*gesture,
                               ui::stepped(gestureActions(), shortcuts_.actionFor(*gesture), step));
        }
    } else if (id == keysResetId) {
        editor_.resetKeys();
    } else if (const auto key = parsed(id, keyPrefix)) {
        runKey(key->first, key->second);
    }
}

void ShortcutSettings::runKey(input::Action action, std::string_view verb) {
    const std::vector<input::Combo> combos = shortcuts_.keysOf(action);
    if (verb == "add") {
        editor_.begin(action);
    } else if (verb == "reset") {
        editor_.resetKeys(action);
    } else if (const std::optional<std::size_t> at = removedAt(verb); at && *at < combos.size()) {
        editor_.removeKey(action, combos[*at]);
    }
}

} // namespace opensu::app
