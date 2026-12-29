// shortcut_settings — the Settings screen's Shortcuts page: every action with its keys, the ones
// that also work over a game marked so. An action's own page lists each key, removable, adds one
// by pressing it through `ShortcutEditor`'s capture, and restores the shipped ones. The Controllers
// page's rows for what holding and double pressing Guide and quick settings do. Guide chords are
// set on the mapping card (`MappingEditor::openGuideChords`).
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "input/shortcuts.hpp"
#include "shortcut_editor.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class ShortcutSettings {
  public:
    ShortcutSettings(ShortcutEditor& editor, const input::Shortcuts& shortcuts)
        : editor_{editor}, shortcuts_{shortcuts} {
    }

    /// The keys page's id.
    static constexpr std::string_view keysPageId = "shortcuts";

    /// What a hold and a double press of Guide do, and of quick settings on a machine with that
    /// button, under a heading.
    [[nodiscard]] std::vector<ui::SettingsRow> buttonRows() const;
    /// The keys page or an action's page, by id.
    [[nodiscard]] std::optional<ui::SettingsCategory> page(const std::string& id) const;
    [[nodiscard]] static bool owns(const std::string& id);
    /// Acts on row `id`; `step` places on for a choice.
    void run(const std::string& id, int step);

  private:
    [[nodiscard]] ui::SettingsCategory keysPage() const;
    [[nodiscard]] ui::SettingsCategory keyPage(input::Action action) const;
    void runKey(input::Action action, std::string_view verb);

    ShortcutEditor& editor_;
    const input::Shortcuts& shortcuts_;
};

} // namespace opensu::app
