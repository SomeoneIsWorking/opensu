// shortcut_settings — the Settings screen's Shortcuts and Guide chords pages. Shortcuts lists the
// menus' actions with their keys; Guide chords lists the actions that also work over a game, with
// their pad chords and keys. An action's own page lists each binding, removable, and adds one by
// pressing it through `ShortcutEditor`'s capture; a pad chord can also be named from two lists of
// buttons. Both pages and each action's page restore the shipped ones.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "input/shortcuts.hpp"
#include "shortcut_editor.hpp"
#include "ui/setting_row.hpp"

namespace paintedwall::app {

class ShortcutSettings {
  public:
    ShortcutSettings(ShortcutEditor& editor, const input::Shortcuts& shortcuts)
        : editor_{editor}, shortcuts_{shortcuts} {
    }

    /// The keys page's id.
    static constexpr std::string_view keysPageId = "shortcuts";
    /// The Guide chords page's id.
    static constexpr std::string_view chordsPageId = "chords";

    /// The keys page, the chords page or an action's page of either, by id.
    [[nodiscard]] std::optional<ui::SettingsCategory> page(const std::string& id) const;
    [[nodiscard]] static bool owns(const std::string& id);
    /// Acts on row `id`; `step` moves a picked button (A is 1).
    void run(const std::string& id, int step);

  private:
    [[nodiscard]] ui::SettingsCategory keysPage() const;
    [[nodiscard]] ui::SettingsCategory chordsPage() const;
    [[nodiscard]] ui::SettingsCategory keyPage(input::Action action) const;
    [[nodiscard]] ui::SettingsCategory chordPage(input::Action action) const;
    /// The action's keys, Add a key and Restore its keys.
    void addKeyRows(ui::SettingsCategory& page, input::Action action) const;
    void runKey(input::Action action, std::string_view verb);
    void runChord(input::Action action, std::string_view verb, int step);
    /// The chord being named for `action`.
    [[nodiscard]] input::PadChord draft(input::Action action) const;

    ShortcutEditor& editor_;
    const input::Shortcuts& shortcuts_;
    std::map<input::Action, input::PadChord> drafts_;
};

} // namespace paintedwall::app
