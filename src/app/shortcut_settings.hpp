// shortcut_settings — the Settings screen's Shortcuts page: every action with its keys, the ones
// that also work over a game marked so. An action's own page lists each key, removable, adds one
// by pressing it through `ShortcutEditor`'s capture, and restores the shipped ones. Guide chords
// are set on the mapping card (`MappingEditor::openGuideChords`).
#pragma once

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

    /// The keys page or an action's page, by id.
    [[nodiscard]] std::optional<ui::SettingsCategory> page(const std::string& id) const;
    [[nodiscard]] static bool owns(const std::string& id);
    /// Acts on row `id`.
    void run(const std::string& id);

  private:
    [[nodiscard]] ui::SettingsCategory keysPage() const;
    [[nodiscard]] ui::SettingsCategory keyPage(input::Action action) const;
    void runKey(input::Action action, std::string_view verb);

    ShortcutEditor& editor_;
    const input::Shortcuts& shortcuts_;
};

} // namespace paintedwall::app
