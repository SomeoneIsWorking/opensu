// What Quick settings holds: the default tabs until the player changes them, items moved within
// and across categories, categories and tabs moved, removed and renamed, a pin from Settings added
// and taken out, the Game tab always there and holding nothing of its own, and the layout kept
// across a restart in the settings file.
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "quick_layout.hpp"
#include "settings/settings.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using app::ItemPlace;
using test::expect;

struct Rig {
    Rig()
        : scratch{OPENSU_TEST_SCRATCH, "quick-layout"},
          preferences{settings::Store{scratch.path() / "settings.json"}, [](const std::string&) {
                      }} {
    }

    [[nodiscard]] settings::Settings onDisk() const {
        return settings::Store{scratch.path() / "settings.json"}.load();
    }
    [[nodiscard]] std::vector<std::string> rows(std::size_t tab, std::size_t category) const {
        std::vector<std::string> ids;
        const settings::QuickLayout layout = editor.layout();
        for (const settings::QuickPin& pin : layout.tabs[tab].categories[category].items) {
            ids.push_back(pin.row);
        }
        return ids;
    }

    test::ScratchDir scratch;
    app::Preferences preferences;
    app::QuickLayoutEditor editor{preferences};
};

void defaultsAreTheAgreedTabs() {
    Rig rig;
    const settings::QuickLayout layout = rig.editor.layout();
    expect(layout.tabs.size() == 4 && layout.tabs[0].icon == "sliders" &&
               layout.tabs[1].icon == "play" && layout.tabs[1].game &&
               layout.tabs[2].icon == "display" && layout.tabs[3].icon == "gamepad",
           "System, Game, View and Device tabs, each an icon");
    expect(rig.editor.gameTab() == 1, "the Game tab is second");
    expect(rig.rows(0, 0) == std::vector<std::string>{"system.volume", "system.mute"},
           "System starts with Sound: Volume and Mute");
    expect(layout.tabs[3].categories.front().items ==
               std::vector<settings::QuickPin>{app::QuickLayoutEditor::padsPin(),
                                               app::QuickLayoutEditor::mouseModePin()},
           "Device starts with each pad and its battery, and the mouse mode");
    expect(std::ranges::any_of(layout.tabs[0].categories,
                               [](const settings::QuickCategory& category) {
                                   return category.items ==
                                          std::vector<settings::QuickPin>{
                                              app::QuickLayoutEditor::bluetoothPin()};
                               }),
           "System holds the Bluetooth switch");
    expect(!rig.onDisk().quickSettings, "unset until the player changes it");
}

void itemsMoveAcrossCategories() {
    Rig rig;
    ItemPlace at = rig.editor.moveItem({0, 0, 0}, 1);
    expect(at == ItemPlace{0, 0, 1} && rig.rows(0, 0).back() == "system.volume",
           "Down moves Volume under Mute");
    at = rig.editor.moveItem(at, 1);
    expect(at == ItemPlace{0, 1, 0} && rig.rows(0, 1).front() == "system.volume",
           "past its category's end it heads the next category");
    at = rig.editor.moveItem(at, -1);
    expect(at == ItemPlace{0, 0, 1}, "Up at a category's top ends the one above");
    const ItemPlace first = rig.editor.moveItem({0, 0, 0}, -1);
    expect(first == ItemPlace{0, 0, 0}, "the tab's first item goes no higher");
    expect(rig.onDisk().quickSettings.has_value(), "a move is kept");
}

void categoriesAndTabsChange() {
    Rig rig;
    expect(rig.editor.moveCategory(0, 0, 1) == 1 &&
               rig.editor.layout().tabs[0].categories[1].name == "Sound",
           "a category moves down");
    rig.editor.renameCategory(0, 1, "Audio");
    expect(rig.editor.layout().tabs[0].categories[1].name == "Audio", "and is renamed");
    const std::size_t added = rig.editor.addCategory(0, {});
    expect(rig.editor.layout().tabs[0].categories[added].name == "New category" &&
               rig.editor.layout().tabs[0].categories[added].items.empty(),
           "an added category is empty, with a name to change");
    rig.editor.removeCategory(0, added);
    const std::size_t tab = rig.editor.addTab(app::QuickIcon::Star);
    expect(rig.editor.layout().tabs.size() == 5 && rig.editor.layout().tabs[tab].icon == "star" &&
               !rig.editor.layout().tabs[tab].game,
           "a tab is added last with its icon");
    rig.editor.setIcon(tab, app::QuickIcon::Moon);
    expect(rig.editor.moveTab(tab, -1) == 3 && rig.editor.layout().tabs[3].icon == "moon",
           "its icon changes and it moves left");
    expect(rig.editor.removeTab(3) && rig.editor.layout().tabs.size() == 4, "and it is removed");
    expect(!rig.editor.removeTab(1) && rig.editor.layout().tabs[1].game,
           "the Game tab is not removed");
    expect(rig.editor.moveTab(1, 1) == 2 && rig.editor.gameTab() == 2, "but it moves");
    rig.editor.addCategory(2, "Mine");
    rig.editor.addItem(2, 0, {"audio", "system.volume", "Volume"});
    expect(rig.editor.layout().tabs[2].categories.empty(),
           "and holds no categories or items of its own");
    rig.editor.removeItem({0, 1, 0});
    expect(rig.rows(0, 1).size() == 1, "an item is removed");
}

void aPinFromSettingsComesAndGoes() {
    Rig rig;
    const settings::QuickPin night{"display", "system.nightLight", "Night light"};
    expect(rig.editor.pinned(night), "Night light is in by default");
    expect(!rig.editor.togglePin(night) && !rig.editor.pinned(night), "taken out");
    expect(rig.editor.togglePin(night) && rig.editor.pinned(night), "and added again");
    const settings::QuickLayout layout = rig.editor.layout();
    expect(layout.tabs[0].categories.back().items.back() == night,
           "to the end of the first tab's last category");
    rig.editor.addItem(0, 0, {"audio", "system.volume", "Volume"});
    expect(rig.rows(0, 0).size() == 2, "an item already in a category is not added twice");
}

void theLayoutIsKept() {
    Rig rig;
    rig.editor.addTab(app::QuickIcon::Network);
    rig.editor.renameCategory(4, 0, "Online");
    rig.editor.addItem(4, 0, {"lan", "lan.name", "Name on the network"});
    const settings::Settings kept = rig.onDisk();
    expect(kept.quickSettings == rig.editor.layout(),
           "tabs, icons, names, items and the Game tab read back as written");
    expect(kept.quickSettings.value().tabs[4].categories[0].items[0].label == "Name on the network",
           "with the label an item shows where this machine lacks its row");
}

void aLayoutWithoutTheGameTabGetsIt() {
    Rig rig;
    settings::QuickLayout older = app::QuickLayoutEditor::defaults();
    std::erase_if(older.tabs, [](const settings::QuickTab& tab) {
        return tab.game;
    });
    rig.editor.keep(older);
    const settings::QuickLayout now = rig.editor.layout();
    expect(now.tabs.size() == 4 && now.tabs[1].game,
           "a layout kept before the Game tab gets it second");
}

/// Pins saved while Controls and Devices were pages of their own, and Appearance had the screen's
/// rows, lead to the pages those rows are on now.
void olderPinsFollowTheirRows() {
    Rig rig;
    std::ofstream{rig.scratch.path() / "settings.json"} << R"({"quickSettings": {"tabs": [
        {"icon": "sliders", "categories": [{"name": "Mine", "items": [
            ["devices", "wifi", "Wi-Fi"], ["devices", "bluetooth", "Bluetooth"],
            ["devices", "pads", "Controllers"], ["devices", "disconnect", "Disconnect"],
            ["controls", "mapping.mouseMode", "Mouse mode"],
            ["appearance", "system.scale", "Interface size"],
            ["appearance", "iconSize", "Icon size"], ["saves", "saves.share", "Share saves"]]}]}]}})";
    const std::vector<settings::QuickPin> items =
        test::need(rig.onDisk().quickSettings, "the layout saved").tabs[0].categories[0].items;
    expect(items.size() == 8 && items[0] == app::QuickLayoutEditor::wifiPin() &&
               items[1] == app::QuickLayoutEditor::bluetoothPin() &&
               items[2] == app::QuickLayoutEditor::padsPin() &&
               items[3] == app::QuickLayoutEditor::disconnectPin() &&
               items[4] == app::QuickLayoutEditor::mouseModePin(),
           "Devices' and Controls' pins");
    expect(items[5].page == "display" && items[6].page == "appearance" &&
               items[7].page == "profiles",
           "the interface size is on Display, the icon size where it was, the saves with the "
           "profiles");
}

} // namespace

/// A row its owner keeps out of Quick settings is not offered there, though it is a switch.
void aRowCanBeKeptOut() {
    ui::SettingsRow pick = ui::makeToggle("lanroms.all:peer:snes", "Whole console", "", true);
    expect(app::QuickLayoutEditor::pinnable(pick), "a switch can be pinned");
    pick.pinnable = false;
    expect(!app::QuickLayoutEditor::pinnable(pick), "one its owner keeps out cannot");
}

int main() try {
    defaultsAreTheAgreedTabs();
    itemsMoveAcrossCategories();
    categoriesAndTabsChange();
    aPinFromSettingsComesAndGoes();
    theLayoutIsKept();
    aLayoutWithoutTheGameTabGetsIt();
    aRowCanBeKeptOut();
    olderPinsFollowTheirRows();
    std::printf("quick layout: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
