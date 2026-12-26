// settings_groups — which pages of Settings are inside an entry of its list. Network, Devices,
// Runners and System hold pages alone; Library and Game settings have rows of their own and hold
// more pages. A page inside is a row with its name and icon, which opens it.
#pragma once

#include <span>
#include <string_view>
#include <vector>

#include "ui/setting_row.hpp"

namespace opensu::app {

/// A page in a group, and the line its row reads.
struct GroupedPage {
    std::string_view id;
    std::string_view note;
};

struct SettingsGroup {
    /// The entry's id: a page's of its own, or one only the group has.
    std::string_view id;
    std::string_view label;
    ui::Icon icon;
    std::span<const GroupedPage> pages;
};

/// The group the page `page` is in; null for one that is an entry of the list itself.
[[nodiscard]] const SettingsGroup* settingsGroupOf(std::string_view page) noexcept;
/// The Settings list over `pages`: each page, or its group where the group or the first of its
/// pages stands. A group has a row for each of its pages that is in `pages`, after the first
/// section of its own rows, where they show as the entry opens.
[[nodiscard]] std::vector<ui::SettingsCategory>
settingsList(const std::vector<ui::SettingsCategory>& pages);

} // namespace opensu::app
