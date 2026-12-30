// interface_size_setting — the Interface size slider: from `settings::minUiScale` to `maxUiScale`
// in `uiScaleStep`s, kept for the screen it was set on (`settings::Settings::screenUiScales`).
#pragma once

#include <string>

#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

/// The screen openSU shows on.
struct SizedScreen {
    /// `display::DrmScreen::identity`; empty where there is none to know it by.
    std::string identity;
    std::string name;

    bool operator==(const SizedScreen&) const = default;
};

/// A screen by its `display::DrmScreen` facts, a handheld's own by that and another by its maker's
/// name for it.
[[nodiscard]] SizedScreen sizedScreenOf(std::string identity, const std::string& connector,
                                        const std::string& monitorName);

/// The interface size on `screen`, in percent.
[[nodiscard]] int interfaceSize(const settings::Settings& values, const SizedScreen& screen);

/// The row as `id`, on the size of `screen`.
[[nodiscard]] ui::SettingsRow interfaceSizeRow(std::string id, const settings::Settings& values,
                                               const SizedScreen& screen);

/// Saves the size the slider was moved to for `screen`; the caller lays the screen out again.
void setInterfaceSize(Preferences& preferences, const SizedScreen& screen, int percent);

} // namespace opensu::app
