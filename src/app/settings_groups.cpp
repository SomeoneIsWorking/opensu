#include "settings_groups.hpp"

#include <algorithm>
#include <array>
#include <string>

#include "achievement_settings.hpp"
#include "agent_access.hpp"
#include "artwork_settings.hpp"
#include "browser_shortcuts.hpp"
#include "device_pages.hpp"
#include "emulator_settings.hpp"
#include "lan_settings.hpp"
#include "layer_settings.hpp"
#include "notification_settings.hpp"
#include "online_play.hpp"
#include "plugin_settings.hpp"
#include "profile_settings.hpp"
#include "settings_pages.hpp"
#include "wine_settings.hpp"

namespace opensu::app {
namespace {

constexpr std::array libraryPages{
    GroupedPage{installsPageId, "Where each store's games go"},
    GroupedPage{ArtworkSettings::categoryId, "Covers and the consoles' pictures"}};
constexpr std::array networkPages{
    GroupedPage{devicesWifiPage, "The networks in reach"},
    GroupedPage{LanSettings::categoryId,
                "Other devices with " OPENSU_DISPLAY_NAME " at home, and their games"},
    GroupedPage{OnlinePlay::categoryId, "Games with friends over the internet"},
    GroupedPage{LayerSettings::streamingId, "Games played from another device"}};
constexpr std::array devicePages{
    GroupedPage{devicesBluetoothPage, "Pair, connect and forget"},
    GroupedPage{devicesControllersPage, "The connected ones: player, colour, vibration"},
    GroupedPage{devicesButtonsPage, "Guide button, mappings, chords and the keyboard"},
    GroupedPage{devicesPairedPage,
                "Your other devices with " OPENSU_DISPLAY_NAME ": install games there"}};
constexpr std::array gamePages{
    GroupedPage{AchievementSettings::categoryId, "RetroAchievements, for ROMs"}};
constexpr std::array runnerPages{
    GroupedPage{WineSettings::categoryId, "What runs Windows games"},
    GroupedPage{EmulatorSettings::categoryId, "What plays each console's games"}};
constexpr std::array systemPages{
    GroupedPage{ProfileSettings::categoryId, "Who plays, and where saves are shared"},
    GroupedPage{NotificationSettings::pageId, "Friends' new messages"},
    GroupedPage{PluginSettings::categoryId, "What is added to " OPENSU_DISPLAY_NAME},
    GroupedPage{BrowserShortcuts::categoryId, "Pages to open while playing"},
    GroupedPage{AgentAccess::pageId, "Whether agents may use this device"},
    GroupedPage{aboutCategoryId, "Version, updates and where things are kept"}};

constexpr std::array groups{
    SettingsGroup{libraryPageId, "Library", ui::Icon::Books, libraryPages},
    SettingsGroup{"network", "Network", ui::Icon::Nodes, networkPages},
    SettingsGroup{"devices", "Devices", ui::Icon::QuickGamepad, devicePages},
    SettingsGroup{LayerSettings::gamesId, "Game settings", ui::Icon::QuickSliders, gamePages},
    SettingsGroup{"runners", "Runners", ui::Icon::QuickPlay, runnerPages},
    SettingsGroup{"system", "System", ui::Icon::Gear, systemPages}};

const ui::SettingsCategory* pageIn(const std::vector<ui::SettingsCategory>& pages,
                                   std::string_view id) {
    const auto found = std::ranges::find(pages, id, &ui::SettingsCategory::id);
    return found == pages.end() ? nullptr : &*found;
}

ui::SettingsCategory listedAs(const SettingsGroup& group,
                              const std::vector<ui::SettingsCategory>& pages) {
    const ui::SettingsCategory* const own = pageIn(pages, group.id);
    ui::SettingsCategory listed =
        own != nullptr
            ? *own
            : ui::SettingsCategory{std::string{group.id}, std::string{group.label}, {}, group.icon};
    std::vector<ui::SettingsRow> inside;
    for (const GroupedPage& in : group.pages) {
        if (const ui::SettingsCategory* const page = pageIn(pages, in.id)) {
            ui::SettingsRow row = ui::makePage(page->id, page->label, std::string{in.note}, "");
            row.icon = page->icon;
            inside.push_back(std::move(row));
        }
    }
    const auto isHeading = [](const ui::SettingsRow& row) {
        return row.kind == ui::RowKind::Heading;
    };
    auto at = listed.rows.end();
    if (!listed.rows.empty() && isHeading(listed.rows.front()) && !inside.empty()) {
        at = std::find_if(listed.rows.begin() + 1, listed.rows.end(), isHeading);
        inside.insert(inside.begin(), ui::makeHeading("More"));
    }
    listed.rows.insert(at, inside.begin(), inside.end());
    return listed;
}

} // namespace

const SettingsGroup* settingsGroupOf(std::string_view page) noexcept {
    const auto* const found = std::ranges::find_if(groups, [page](const SettingsGroup& group) {
        return std::ranges::find(group.pages, page, &GroupedPage::id) != group.pages.end();
    });
    return found == groups.end() ? nullptr : found;
}

std::vector<ui::SettingsCategory> settingsList(const std::vector<ui::SettingsCategory>& pages) {
    std::vector<ui::SettingsCategory> list;
    for (const ui::SettingsCategory& page : pages) {
        const auto* const own = std::ranges::find(groups, page.id, &SettingsGroup::id);
        const SettingsGroup* const group = own != groups.end() ? own : settingsGroupOf(page.id);
        if (group == nullptr) {
            list.push_back(page);
        } else if (pageIn(list, group->id) == nullptr) {
            list.push_back(listedAs(*group, pages));
        }
    }
    return list;
}

} // namespace opensu::app
