#include "settings_controller.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <variant>

#include "build_version.hpp"
#include "device_pages.hpp"
#include "layered_editor.hpp"
#include "library/add_game_offer.hpp"
#include "library/cli_stores.hpp"
#include "library/steam.hpp"
#include "library/text_fold.hpp"
#include "lucent/text.h"
#include "privacy_policy.hpp"
#include "settings/install_folders.hpp"
#include "settings/setting_schema.hpp"
#include "settings_groups.hpp"
#include "settings_screen.hpp"
#include "ui/interface_input.hpp"
#include "web_browser.hpp"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;
using gpu2d::ui::Screen;
using ui::RowKind;
using ui::SettingsRow;

/// How often the Performance page reads the sensors again while it is shown.
constexpr std::chrono::seconds readingsEvery{1};
constexpr const char* keyboardId = "keyboard";
constexpr const char* facePositionsId = "facePositions";
constexpr const char* heroPagesId = "heroPages";
constexpr const char* wifiPercentId = "wifiPercent";
constexpr const char* keyboardSizeId = "keyboardSize";
constexpr const char* keyboardLanguageId = "keyboardLanguage";
constexpr const char* seeThroughId = "keyboardSeeThrough";
constexpr const char* hiddenId = "hidden";
/// The keyboard languages Settings offers; none is the system's.
constexpr std::array<std::optional<input::KeyboardLanguage>, 3> keyboardLanguages{
    std::nullopt, input::KeyboardLanguage::English, input::KeyboardLanguage::Turkish};
constexpr const char* emulatorsId = "emulators";
constexpr const char* steamAddId = "steam.add";
constexpr const char* steamResetId = "steam.reset";
constexpr const char* soundsId = "uiSounds";
/// The machine's pages this machine or its network may have at one time and not at another.
constexpr std::array comeAndGo{devicesWifiPage, devicesPerformancePage, devicesPairedPage};
constexpr const char* installDefaultId = "install.default";
constexpr const char* installStoreId = "install.";
constexpr std::string_view storePageId = "store.";

/// The paths of `folders` for a value, or `none` when there are no paths.
std::string listed(const std::vector<fs::path>& folders, const std::string& none) {
    std::string text;
    for (const fs::path& folder : folders) {
        text += (text.empty() ? "" : ", ") + folder.string();
    }
    return text.empty() ? none : text;
}

std::string storeKeyOf(library::Source store) {
    return std::string{installStoreId} + std::string{library::label(store)};
}

/// The page Configure on a store's tile opens.
std::string storePageOf(library::Source store) {
    return std::string{storePageId} + std::string{library::label(store)};
}

/// Whether `screen` is one of Settings': its tabs or a page of them.
bool isSettings(const gpu2d::ui::Screen* screen) {
    return dynamic_cast<const SettingsScreen*>(screen) != nullptr ||
           dynamic_cast<const SettingsSubPage*>(screen) != nullptr;
}

std::string percentOf(int percent) {
    return std::to_string(percent) + "%";
}

/// Steps `value` by `step` (A is 1) around `count` choices.
std::size_t around(std::size_t value, int step, std::size_t count) {
    const auto size = static_cast<int>(count);
    return static_cast<std::size_t>(
        (static_cast<int>(value) + (step == 0 ? 1 : step) % size + size) % size);
}

} // namespace

std::vector<SettingHit> SettingsController::find(std::string_view text) {
    const std::string needle = library::foldText(text);
    if (needle.empty()) {
        return {};
    }
    std::vector<std::pair<int, SettingHit>> ranked;
    std::set<std::string> seen;
    const auto named = [&ranked, &needle](const ui::SettingsCategory& page, std::string where) {
        std::optional<int> best = library::matchRank(library::foldText(page.label), needle);
        for (const ui::OtherName& other : page.alsoCalled) {
            const std::optional<int> rank =
                library::matchRank(library::foldText(other.name), needle);
            if (rank && !other.row.empty()) {
                ranked.emplace_back(
                    *rank,
                    SettingHit{page.id, other.row, other.name, where + " › " + page.label, {}});
                continue;
            }
            best = best && rank ? std::min(*best, *rank) : best ? best : rank;
        }
        if (best) {
            ranked.emplace_back(*best, SettingHit{page.id, {}, page.label, std::move(where), {}});
        }
    };
    const std::vector<ui::SettingsCategory>& every = everyPage();
    for (const ui::SettingsCategory& listed : categories()) {
        if (std::ranges::find(every, listed.id, &ui::SettingsCategory::id) == every.end()) {
            named(listed, "Settings");
        }
    }
    // A page another one also leads to is found where it stands itself.
    for (const ui::SettingsCategory& page : every) {
        seen.insert(page.id);
    }
    for (const ui::SettingsCategory& page : every) {
        const SettingsGroup* const group = settingsGroupOf(page.id);
        const std::string where =
            group != nullptr ? "Settings › " + std::string{group->label} : std::string{"Settings"};
        named(page, where);
        gather(page, SettingHit{page.id, {}, {}, where + " › " + page.label, {}}, needle, ranked,
               seen);
    }
    std::ranges::stable_sort(ranked, {}, &std::pair<int, SettingHit>::first);
    std::vector<SettingHit> hits;
    hits.reserve(ranked.size());
    for (auto& [rank, hit] : ranked) {
        hits.push_back(std::move(hit));
    }
    return hits;
}

const std::vector<ui::SettingsCategory>& SettingsController::categories() {
    static_cast<void>(everyPage());
    return categories_;
}

const std::vector<ui::SettingsCategory>& SettingsController::everyPage() {
    for (const auto& [page, follows] : machineFollows_) {
        freshen(page);
    }
    if (!every_) {
        every_ = build();
        categories_ = settingsList(*every_);
        for (auto& [page, follows] : machineFollows_) {
            follows.built();
        }
    }
    return *every_;
}

void SettingsController::freshen(const std::string& page) {
    const auto follows = machineFollows_.find(page);
    if (!every_ || follows == machineFollows_.end() || !follows->second.stale()) {
        return;
    }
    std::optional<ui::SettingsCategory> now = machinePage(page);
    follows->second.built();
    if (page == devicesControllersPage) {
        ++padPagesRevision_;
    }
    const auto shown = std::ranges::find(*every_, page, &ui::SettingsCategory::id);
    if (now.has_value() != (shown != every_->end())) {
        refresh();
    } else if (now && *now != *shown) {
        *shown = std::move(*now);
        categories_ = settingsList(*every_);
        ++machineRevisions_[page];
    }
}

void SettingsController::markHolding(const std::string& id) {
    if (!every_) {
        return;
    }
    for (auto& [page, follows] : machineFollows_) {
        const auto shown = std::ranges::find(*every_, page, &ui::SettingsCategory::id);
        if (shown != every_->end() &&
            std::ranges::find(shown->rows, id, &SettingsRow::id) != shown->rows.end()) {
            follows.mark();
        }
    }
}

const ui::SettingsCategory& SettingsController::page(const std::string& id) {
    freshen(id);
    const std::vector<ui::SettingsCategory>& shown = every_ ? *every_ : everyPage();
    for (const auto* pages : {&std::as_const(categories_), &shown}) {
        const auto found = std::ranges::find(*pages, id, &ui::SettingsCategory::id);
        if (found != pages->end()) {
            return *found;
        }
    }
    if (const DevicesController* connected = devices();
        connected != nullptr && DevicesController::isPadPage(id)) {
        return pages_.insert_or_assign(id, connected->padPage(id)).first->second;
    }
    if (const auto kept = pages_.find(id); kept != pages_.end()) {
        return kept->second;
    }
    std::optional<ui::SettingsCategory> built = subPage(id);
    return pages_.emplace(id, built ? std::move(*built) : ui::SettingsCategory{id, "", {}})
        .first->second;
}

std::optional<ui::SettingsCategory> SettingsController::subPage(const std::string& id) const {
    if (std::optional<ui::SettingsCategory> found = shortcutPages_.page(id)) {
        return found;
    }
    if (std::optional<ui::SettingsCategory> found = browser_.subPage(id)) {
        return found;
    }
    if (std::optional<ui::SettingsCategory> found = emulators_.subPage(id)) {
        return found;
    }
    if (std::optional<ui::SettingsCategory> found = layers_.listPage(id)) {
        return found;
    }
    if (std::optional<ui::SettingsCategory> found = wine_.subPage(id)) {
        return found;
    }
    if (std::optional<ui::SettingsCategory> found = lanRoms_.subPage(id)) {
        return found;
    }
    if (std::optional<ui::SettingsCategory> found = lanProfiles_.subPage(id)) {
        return found;
    }
    if (id == SteamLibrarySettings::categoryId) {
        return steamPage();
    }
    for (const library::Source store : settings::installStores) {
        if (store != library::Source::Steam && id == storePageOf(store)) {
            return storePage(store);
        }
    }
    return mappings_.settingsPage(id);
}

std::string SettingsController::pageTitle(const std::string& id) {
    return page(id).label;
}

std::string SettingsController::category() const {
    std::string trail;
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->overlay()) {
            continue;
        }
        if (const auto* root = dynamic_cast<const SettingsScreen*>(screen)) {
            trail = root->categoryLabel();
        } else if (!trail.empty()) {
            trail += " › " + screen->title();
        }
    }
    return trail;
}

bool SettingsController::isOpen() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    return std::ranges::any_of(open, isSettings);
}

namespace {

/// Puts `row` first on `page`.
void headWith(ui::SettingsCategory& page, ui::SettingsRow row) {
    page.rows.insert(page.rows.begin(), std::move(row));
}

} // namespace

std::optional<ui::SettingsCategory> SettingsController::machinePage(std::string_view page) const {
    const DevicesController* connected = devices();
    std::optional<std::vector<SettingsRow>> found =
        connected != nullptr ? connected->rows(page) : std::nullopt;
    std::vector<SettingsRow> rows = found ? std::move(*found) : std::vector<SettingsRow>{};
    for (SettingsRow& row : rows) {
        // What is connected comes and goes; Quick settings has pins of its own for it.
        row.pinnable = row.pinnable && row.kind == RowKind::Slider;
    }
    const auto add = [this, &rows](std::initializer_list<SystemControl> controls) {
        for (const SystemControl control : controls) {
            std::ranges::move(system_.rows(control), std::back_inserter(rows));
        }
    };
    const auto made = [&page, &rows](const char* label, ui::Icon icon) {
        return ui::SettingsCategory{std::string{page}, label, std::move(rows), icon};
    };
    if (page == devicesControllersPage) {
        return ui::withIcon(controllersPage(std::move(rows)), ui::Icon::QuickGamepad);
    }
    if (page == devicesButtonsPage) {
        return ui::withIcon(buttonsPage(), ui::Icon::Dpad);
    }
    if (page == devicesAudioPage) {
        return ui::withIcon(audioPage(std::move(rows)), ui::Icon::QuickSound);
    }
    if (page == devicesDisplayPage) {
        add({SystemControl::Brightness, SystemControl::NightLight, SystemControl::InterfaceSize,
             SystemControl::Screen});
    } else if (page == devicesPerformancePage) {
        add({SystemControl::PowerProfile, SystemControl::KeepAwake, SystemControl::ScreenOffAfter,
             SystemControl::Readings});
    }
    if (rows.empty()) {
        return std::nullopt;
    }
    if (page == devicesWifiPage) {
        return made("Wi-Fi", ui::Icon::QuickNetwork);
    }
    if (page == devicesBluetoothPage) {
        return made("Bluetooth", ui::Icon::Bluetooth);
    }
    if (page == devicesDisplayPage) {
        return made("Display", ui::Icon::QuickDisplay);
    }
    if (page == devicesPerformancePage) {
        return made("Performance", ui::Icon::QuickPower);
    }
    return made("Paired devices", ui::Icon::MonitorDown);
}

std::vector<ui::SettingsCategory> SettingsController::build() const {
    const settings::Integrations& in = inForce_.current();
    std::vector<ui::SettingsCategory> pages{ui::withIcon(appearancePage(), ui::Icon::Palette),
                                            ui::withIcon(libraryPage(), ui::Icon::Books)};
    const auto addMachine = [this, &pages](std::initializer_list<const char*> ids) {
        for (const char* id : ids) {
            if (std::optional<ui::SettingsCategory> made = machinePage(id)) {
                pages.push_back(std::move(*made));
            }
        }
    };
    // In the list's order, the pages of a group in theirs (`settingsList`).
    pages.push_back(ui::withIcon(installPage(), ui::Icon::FolderDown));
    pages.push_back(ui::withIcon(artwork_.page(), ui::Icon::Picture));
    addMachine({devicesWifiPage});
    if (in.lan) {
        pages.push_back(ui::withIcon(lan_.page(), ui::Icon::QuickNetwork));
        headWith(pages.back(), IntegrationSettings::removeRow("lan"));
    }
    if (emulators_.playsCores()) {
        // Playing online links two of the runner's cores.
        pages.push_back(ui::withIcon(online_.page(), ui::Icon::Globe));
    }
    if (in.lan) {
        pages.push_back(layers_.streamingPage());
        headWith(pages.back(), lan_.hostingRow());
        std::ranges::move(lan_.advancedStreamingRows(), std::back_inserter(pages.back().rows));
    }
    addMachine({devicesBluetoothPage, devicesControllersPage, devicesButtonsPage, devicesPairedPage,
                devicesDisplayPage, devicesAudioPage, devicesPerformancePage});
    pages.push_back(layers_.gamesPage());
    pages.push_back(ui::withIcon(emulatorsPage(), ui::Icon::Chip));
    if (in.emulators) {
        headWith(pages.back(), IntegrationSettings::removeRow("emulators"));
    }
    if (in.usesWine()) {
        pages.push_back(ui::withIcon(wine_.page(), ui::Icon::Glass));
    }
    if (emulators_.playsCores()) {
        pages.push_back(ui::withIcon(achievements_.page(), ui::Icon::FolderTrophy));
    }
    pages.push_back(ui::withIcon(profilesPage(), ui::Icon::Person));
    if (in.plugins) {
        pages.push_back(ui::withIcon(plugins_.page(), ui::Icon::Puzzle));
        headWith(pages.back(), IntegrationSettings::removeRow("plugins"));
    }
    if (hasWebBrowser()) {
        pages.push_back(ui::withIcon(browser_.page(), ui::Icon::Bookmark));
    }
    if (std::vector<ui::SettingsRow> rows = notifications_.rows(); !rows.empty()) {
        pages.push_back({std::string{NotificationSettings::pageId}, "Notifications",
                         std::move(rows), ui::Icon::Bell});
    }
    if (agents_ != nullptr) {
        pages.push_back(
            {std::string{AgentAccess::pageId}, "Agent access", agents_->rows(), ui::Icon::Chip});
    }
    pages.push_back(ui::withIcon(aboutPage(), ui::Icon::Info));
    return pages;
}

ui::SettingsCategory SettingsController::appearancePage() const {
    const settings::Settings& v = preferences_.values();
    ui::SettingsCategory page{"appearance", "Appearance", {}};
    page.rows.push_back(interfaceThemes_.row());
    if (std::optional<ui::SettingsRow> dark = interfaceThemes_.darkModeRow()) {
        page.rows.push_back(std::move(*dark));
    }
    page.rows.push_back(
        InterfaceThemeSettings::getMoreRow(hooks_.themeUpdates ? hooks_.themeUpdates() : 0));
    if (std::optional<ui::SettingsRow> colours = interfaceThemes_.gameColoursRow()) {
        page.rows.push_back(std::move(*colours));
    }
    if (std::optional<ui::SettingsRow> styles = shelf_.picturedStyle()) {
        page.rows.push_back(std::move(*styles));
    }
    // The tiled Home cuts every cover to its tiles.
    if (!shelf_.tiled()) {
        page.rows.push_back(
            shelf_.coverBehind("What fills the rest of a tile whose cover has another shape"));
    }
    page.rows.push_back(ui::makeToggle(heroPagesId, "Wide picture on a game's page",
                                       "The game's wide picture and logo across the top, where "
                                       "it has them, in place of its cover",
                                       v.heroPages));
    if (shelf_.sized()) {
        page.rows.push_back(shelf_.iconSize("How large the shelf's tiles are"));
    }
    if (shelf_.tiled()) {
        page.rows.push_back(shelf_.homeLayout("How Home lays out its tiles"));
        page.rows.push_back(shelf_.pin("Keep the dock up on Library"));
    }
    page.rows.push_back(ui::makeToggle(wifiPercentId, "Wi-Fi signal in percent",
                                       "Beside the Wi-Fi icon in Quick settings", v.wifiPercent));
    return page;
}

ui::SettingsCategory SettingsController::libraryPage() const {
    const settings::Settings& v = preferences_.values();
    ui::SettingsCategory page{std::string{libraryPageId}, "Library", {}};
    page.rows.push_back(ui::makeHeading("What shows"));
    page.rows.push_back(ui::makeRow("library.home", RowKind::Info, "Home",
                                    "Your installed games and consoles, plus what you add. Add to "
                                    "Home and Remove from Home are in a game's "
                                    "or console's menu and on a game's details page",
                                    ""));
    page.rows.push_back(
        shelf_.sort(shelf_.listed() ? "How Home's games are ordered" : "How games are ordered"));
    if (shelf_.listed()) {
        page.rows.push_back(
            shelf_.listSort("Sort the list by", "How Library's and a folder's games are ordered"));
    }
    page.rows.push_back(shelf_.installedFirst("Games you have not installed come after the rest"));
    std::ranges::move(shelf_.filters(), std::back_inserter(page.rows));
    ui::SettingsRow hidden = ui::makeRow(
        hiddenId, RowKind::Action, "Show hidden games again", "Brings back every game you hid",
        v.hidden.keys().empty() ? "None hidden"
                                : lucent::text::counted(v.hidden.keys().size(), "game"));
    page.rows.push_back(std::move(hidden));
    ui::SettingsRow picks =
        ui::makeRow(emulatorsId, RowKind::Action, "Reset emulator choices",
                    "Every ROM goes back to its default emulator",
                    layers_.gamePicks() == 0 ? "None chosen"
                                             : lucent::text::counted(layers_.gamePicks(), "game"));
    if (layers_.gamePicks() > 0) {
        picks.confirm = "Every game's own emulator is forgotten, and each console's stays.";
    }
    page.rows.push_back(std::move(picks));
    std::ranges::move(romFolders_.rows(), std::back_inserter(page.rows));
    if (!library::addGameOffer().empty()) {
        std::ranges::move(gameFolders_.rows(), std::back_inserter(page.rows));
    }
    if (!inForce_.current().lists(library::Source::Steam)) {
        return page;
    }
    page.rows.push_back(ui::makeHeading("Steam"));
    page.rows.push_back(ui::makeRow(
        "steam.list", RowKind::Info, "Steam install folders",
        std::string{v.steamRoots.empty() && !defaults_.steamRoots.empty()
                        ? ui::startedWith
                        : std::string_view{"Applies after a restart"}},
        listed(v.steamRoots.empty() ? defaults_.steamRoots : v.steamRoots, "Found automatically")));
    page.rows.push_back(ui::makeRow(steamAddId, RowKind::Folder, "Add a Steam install folder",
                                    "The folder that holds steamapps", ""));
    page.rows.push_back(ui::makeRow(steamResetId, RowKind::Action, "Find Steam automatically",
                                    "Forgets the folders you added", ""));
    return page;
}

ui::SettingsCategory SettingsController::steamPage() const {
    // Through fumarole there is no client to ask: the libraries Steam recorded are listed as they
    // are, where fumarole finds and updates the games Steam installed.
    ui::SettingsCategory page =
        clientSteam() ? steamLibraries_.page() : steamLibraries_.recordedPage();
    page.id = std::string{SteamLibrarySettings::categoryId};
    page.label = "Steam";
    std::vector<ui::SettingsRow> rows = integrations_.steamRows();
    if (!rows.empty() && !page.rows.empty()) {
        rows.push_back(ui::makeHeading("Libraries"));
    }
    page.rows.insert(page.rows.begin(), rows.begin(), rows.end());
    if (page.rows.empty()) {
        page.rows.push_back(ui::makeRow("steam.fumarole", RowKind::Info, "Through fumarole",
                                        "Steam's games without the Steam client", ""));
    }
    page.rows.push_back(ui::makeHeading("Installs"));
    page.rows.push_back(storeFolderRow(library::Source::Steam));
    return page;
}

ui::SettingsCategory SettingsController::storePage(library::Source store) const {
    return {storePageOf(store), std::string{library::label(store)}, {storeFolderRow(store)}};
}

bool SettingsController::clientSteam() const {
    const settings::SteamUse steam = inForce_.current().steam;
    return steam != settings::SteamUse::Off && steam != settings::SteamUse::Fumarole;
}

ui::SettingsCategory SettingsController::emulatorsPage() const {
    return emulators_.page(layers_.pageRows());
}

ui::SettingsCategory SettingsController::audioPage(std::vector<ui::SettingsRow> connected) const {
    ui::SettingsCategory page{devicesAudioPage, "Audio", {}};
    page.rows.push_back(ui::makeHeading("Everything you hear"));
    for (const SystemControl setting : {SystemControl::Volume, SystemControl::Mute}) {
        std::ranges::move(system_.rows(setting), std::back_inserter(page.rows));
    }
    std::ranges::move(connected, std::back_inserter(page.rows));
    page.rows.push_back(ui::makeHeading("Interface"));
    const int volume = preferences_.values().interfaceVolume;
    page.rows.push_back(ui::makeSlider(soundsId, "Interface sounds volume",
                                       volume == 0 ? "Off: the menus make no sound"
                                                   : "The menus' sounds and music, not the games'",
                                       ui::SliderRange{.level = volume,
                                                       .low = 0,
                                                       .high = settings::maxInterfaceVolume,
                                                       .step = settings::interfaceVolumeStep,
                                                       .unit = "%"}));
    page.rows.push_back(interfaceSounds_.row());
    page.rows.push_back(interfaceSounds_.musicRow());
    return page;
}

ui::SettingsCategory
SettingsController::controllersPage(std::vector<ui::SettingsRow> connected) const {
    ui::SettingsCategory page{devicesControllersPage, "Controllers", {}};
    page.alsoCalled = {{"Connected controllers", {}}};
    page.note = "Press a button on a controller to find it here";
    std::ranges::move(connected, std::back_inserter(page.rows));
    if (std::vector<SettingsRow> lights = system_.rows(SystemControl::StickLights);
        !lights.empty()) {
        page.rows.push_back(ui::makeHeading("Lights"));
        std::ranges::move(lights, std::back_inserter(page.rows));
    }
    page.rows.push_back(ui::makeHeading("Every controller"));
    page.rows.push_back(
        ui::withIcon(ui::makePage(devicesButtonsPage, "Buttons and shortcuts",
                                  "Guide button, mappings, chords and the keyboard", {}),
                     ui::Icon::Dpad));
    if (const DevicesController* here = devices();
        here != nullptr && here->rows(devicesBluetoothPage)) {
        page.rows.push_back(ui::withIcon(
            ui::makePage(devicesBluetoothPage, "Add a controller", "Pair it over Bluetooth", {}),
            ui::Icon::Bluetooth));
    }
    return page;
}

ui::SettingsCategory SettingsController::buttonsPage() const {
    ui::SettingsCategory page{devicesButtonsPage, "Buttons and shortcuts", {}};
    page.alsoCalled = {{"Controls", {}}, {"Shortcut remapping", {}}};
    std::ranges::move(shortcutPages_.buttonRows(), std::back_inserter(page.rows));
    page.rows.push_back(ui::makeHeading("Buttons"));
    std::ranges::move(mappings_.settingsRows(), std::back_inserter(page.rows));
    page.rows.push_back(ui::makeToggle(facePositionsId, "Button prompts by position",
                                       "Prompts show where A, B, X and Y sit instead of their "
                                       "letters, the same on every controller",
                                       preferences_.values().facePositions));
    page.rows.push_back(
        ui::withIcon(ui::makePage(std::string{ShortcutSettings::keysPageId}, "Shortcuts",
                                  "The keys that drive " OPENSU_DISPLAY_NAME "'s menus", {}),
                     ui::Icon::Keyboard));
    page.rows.push_back(mappings_.guideChordsRow());
    std::ranges::move(wiiRemotes_.rows(), std::back_inserter(page.rows));
    page.rows.push_back(ui::makeHeading("On-screen keyboard"));
    page.rows.push_back(
        ui::makeChoice(keyboardId, "Keyboard", "The on-screen keyboard the fields open",
                       ui::optionsOf(input::allKeyboardStyles, preferences_.values().keyboard.style,
                                     [](input::KeyboardStyle style) {
                                         return std::string{input::label(style)};
                                     })));
    page.rows.push_back(ui::makeSlider(keyboardSizeId, "Keyboard size",
                                       "How large the on-screen keyboard is",
                                       ui::SliderRange{.level = preferences_.values().keyboard.size,
                                                       .low = input::minKeyboardSize,
                                                       .high = input::maxKeyboardSize,
                                                       .step = input::keyboardSizeStep,
                                                       .unit = "%"}));
    page.rows.push_back(ui::makeChoice(
        keyboardLanguageId, "Keyboard language", "Whose letters the on-screen keyboard has",
        ui::optionsOf(keyboardLanguages, preferences_.values().keyboard.language,
                      [](std::optional<input::KeyboardLanguage> language) {
                          return language ? std::string{input::label(*language)}
                                          : std::string{"The system's"};
                      })));
    page.rows.push_back(
        ui::makeSlider(seeThroughId, "See-through touch keyboard",
                       "How much of a game shows through the keyboard you touch over it",
                       ui::SliderRange{.level = preferences_.values().keyboard.seeThrough,
                                       .low = input::minSeeThrough,
                                       .high = input::maxSeeThrough,
                                       .step = input::seeThroughStep,
                                       .unit = "%"}));
    return page;
}

ui::SettingsCategory SettingsController::profilesPage() const {
    ui::SettingsCategory page = profiles_.page();
    page.label = "Profiles and saves";
    std::vector<SettingsRow> saves = saves_.rows();
    page.alsoCalled = {{"Saves", saves.front().id}};
    page.rows.push_back(ui::makeHeading("Saves"));
    std::ranges::move(saves, std::back_inserter(page.rows));
    return page;
}

ui::SettingsCategory SettingsController::installPage() const {
    const settings::InstallFolders& folders = preferences_.values().installFolders;
    ui::SettingsCategory page{std::string{installsPageId}, "Install folders", {}};
    page.rows.push_back(ui::makeRow(installDefaultId, RowKind::Folder, "Default install folder",
                                    "Where games install unless a store has its own folder",
                                    folders.defaultFolder().empty()
                                        ? "Not set: each store's own"
                                        : folders.defaultFolder().string()));
    for (const library::Source store : settings::installStores) {
        if (inForce_.current().lists(store)) {
            page.rows.push_back(storeFolderRow(store));
        }
    }
    return page;
}

ui::SettingsRow SettingsController::storeFolderRow(library::Source store) const {
    const settings::Destination destination =
        preferences_.values().installFolders.resolve(store, hooks_.storeFolders());
    std::string note;
    switch (destination.origin) {
    case settings::FolderOrigin::Store:
        note = "Set for this store";
        break;
    case settings::FolderOrigin::Default:
        note = "From the default install folder";
        break;
    case settings::FolderOrigin::StoreOwn:
        note = std::string{library::label(store)} + "'s own default";
        break;
    }
    std::string value = destination.folder.string();
    const bool fumarole =
        store == library::Source::Steam && inForce_.current().steam == settings::SteamUse::Fumarole;
    if (fumarole && destination.origin == settings::FolderOrigin::StoreOwn) {
        note = value.empty() ? "fumarole's own default" : "Steam's own library";
    } else if (store == library::Source::Steam && !fumarole) {
        note += ", added to Steam as a library";
    }
    if (value.empty() && fumarole) {
        // fumarole installs into its own folder when it is given none and Steam has no library.
        value = config::shownPath(defaults_.fumaroleDataDir / "apps", defaults_.home);
    } else if (value.empty()) {
        value = "Steam's default library (shown while Steam runs)";
    }
    return ui::makeRow(storeKeyOf(store), RowKind::Folder,
                       std::string{library::label(store)} + " install folder", note, value);
}

ui::SettingsCategory SettingsController::aboutPage() const {
    ui::SettingsCategory page{
        std::string{aboutCategoryId},
        "About",
        {ui::makeRow("about.version", RowKind::Info, "Version",
                     "This build of " OPENSU_DISPLAY_NAME,
                     buildVersion.empty() ? "Unknown" : std::string{buildVersion}),
         ui::makeRow(std::string{updatesRowId}, RowKind::Action, "Updates", hooks_.updatesCover(),
                     hooks_.updatesSummary()),
         ui::makeHeading("Where " OPENSU_DISPLAY_NAME " keeps things"),
         ui::makeRow("about.settings", RowKind::Info, "Settings file",
                     config::shownPath(defaults_.configDir / "settings.json", defaults_.home), ""),
         ui::makeRow("about.data", RowKind::Info,
                     library::cliStoresRun() ? "Data folder: sign-ins and GOG installs"
                                             : "Data folder: sign-ins",
                     config::shownPath(defaults_.dataDir, defaults_.home), ""),
         ui::makeRow("about.cache", RowKind::Info, "Cache folder: artwork and sounds",
                     config::shownPath(defaults_.cacheDir, defaults_.home), "")}};
    if (!privacyPolicy.empty()) {
        page.rows.push_back(ui::makeRow("about.privacy", RowKind::Info, "Privacy policy",
                                        std::string{privacyPolicy}, ""));
    }
    return page;
}

void SettingsController::open(StepOut out) {
    show({}, {}, std::move(out));
}

void SettingsController::openCategory(const std::string& id) {
    show(id);
}

void SettingsController::gather(const ui::SettingsCategory& shown, const SettingHit& at,
                                std::string_view needle,
                                std::vector<std::pair<int, SettingHit>>& ranked,
                                std::set<std::string>& seen) {
    for (const ui::SettingsRow& row : shown.rows) {
        if (row.kind == ui::RowKind::Heading || row.id.empty()) {
            continue;
        }
        SettingHit hit{at.category, row.id, row.label, at.where, at.pages};
        if (const std::optional<int> rank =
                library::matchRank(library::foldText(row.label), needle)) {
            ranked.emplace_back(*rank, hit);
        }
        // A page of game settings opens its own editor, not a page of rows.
        if (row.kind != ui::RowKind::Page || layers_.contextOf(row.id) ||
            !seen.insert(row.id).second) {
            continue;
        }
        const ui::SettingsCategory& inner = page(row.id);
        hit.where += " › " + (inner.label.empty() ? row.label : inner.label);
        hit.pages.push_back(row.id);
        gather(inner, hit, needle, ranked, seen);
    }
}

void SettingsController::openAt(const std::string& id, const std::string& row,
                                const std::vector<std::string>& pages) {
    show(id, pages.empty() ? row : pages.front());
    for (std::size_t i = 0; i < pages.size(); ++i) {
        navigator_.push(std::make_unique<SettingsSubPage>(
            *this, chrome_, pages[i], i + 1 < pages.size() ? pages[i + 1] : row));
    }
}

void SettingsController::reread() {
    if (preferences_.adoptKeyboard()) {
        hooks_.applyLayout();
    }
    system_.read();
    if (DevicesController* connected = devices()) {
        connected->read();
    }
    emulators_.rescan();
    if (clientSteam()) {
        steamLibraries_.reload();
    } else {
        steamLibraries_.reloadRecorded();
    }
    if (inForce_.current().epic || inForce_.current().gog) {
        wine_.rescan();
    }
    refresh();
}

void SettingsController::show(const std::string& category, const std::string& row, StepOut out) {
    reread();
    if (isOpen()) {
        dropScreens();
    }
    const std::vector<ui::SettingsCategory>& every = everyPage();
    const std::vector<ui::SettingsCategory>& list = categories();
    const auto listed = [&list](std::string_view id) {
        return std::ranges::find(list, id, &ui::SettingsCategory::id) != list.end();
    };
    const SettingsGroup* const group = settingsGroupOf(category);
    const std::string root{group != nullptr ? group->id : std::string_view{category}};
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    if (!listed(root)) {
        navigator_.push(std::make_unique<SettingsScreen>(*this, chrome_, list.front().id,
                                                         std::string{}, std::move(out)));
        return;
    }
    navigator_.push(
        std::make_unique<SettingsScreen>(*this, chrome_, root, group != nullptr ? category : row));
    if (group != nullptr &&
        std::ranges::find(every, category, &ui::SettingsCategory::id) != every.end()) {
        navigator_.push(std::make_unique<SettingsSubPage>(*this, chrome_, category, row));
    }
}

void SettingsController::close() {
    if (!isOpen()) {
        return;
    }
    closeAll();
}

void SettingsController::closeAll() {
    // input-sound.md 3.4 Close: the player dismisses a panel.
    sounds_.play(audio::Effect::Close);
    dropScreens();
}

void SettingsController::dropScreens() {
    if (!hooks_.overGuide()) {
        navigator_.clear();
        return;
    }
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, isSettings);
    if (found != open.end()) {
        navigator_.closeFrom(**found);
    }
}

Screen::BackReply SettingsController::leave() {
    closeAll();
    return Screen::BackReply::Stay;
}

void SettingsController::act(gamepad::Button button) {
    if (shortcutEditor_.capturing()) {
        return;
    }
    if (const std::optional<gpu2d::ui::Action> action =
            ui::interfaceActionOf(button, navigator_.typing())) {
        navigator_.act(*action);
    }
}

std::uint64_t SettingsController::revision(const std::string& page) {
    freshen(page);
    for (const char* other : comeAndGo) {
        freshen(other);
    }
    if (DevicesController::isPadPage(page)) {
        freshen(devicesControllersPage);
        return revision_ + padPagesRevision_;
    }
    const auto own = machineRevisions_.find(page);
    return revision_ + (own != machineRevisions_.end() ? own->second : 0);
}

std::uint64_t SettingsController::revision() {
    std::uint64_t all = revision_;
    for (const auto& [page, follows] : machineFollows_) {
        freshen(page);
    }
    for (const auto& [page, changes] : machineRevisions_) {
        all += changes;
    }
    return all;
}

std::string SettingsController::shownCategory() const {
    std::string shown;
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (const auto* root = dynamic_cast<const SettingsScreen*>(screen)) {
            shown = root->categoryId();
        } else if (dynamic_cast<const SettingsSubPage*>(screen) != nullptr &&
                   settingsGroupOf(screen->id()) != nullptr) {
            shown = screen->id();
        }
    }
    return shown;
}

DevicesController* SettingsController::devicesOf(const std::string& id) const {
    return DevicesController::owns(id) ? devices() : nullptr;
}

void SettingsController::secondary(const ui::SettingsRow& row) {
    const auto act = [this, id = row.id] {
        if (DevicesController* devices =
                DevicesController::isPadPage(id) ? this->devices() : devicesOf(id)) {
            devices->resetOrForget(id);
            mark(devicesControllersPage);
        } else if (EmulatorSettings::owns(id)) {
            emulators_.remove(id);
            refresh();
        } else if (SteamLibrarySettings::owns(id)) {
            steamLibraries_.remove(id);
        }
    };
    if (row.secondaryConfirm.empty()) {
        act();
        return;
    }
    navigator_.push(gpu2d::ui::confirm(row.secondary + " " + row.label + "?", row.secondaryConfirm,
                                       row.secondary, act));
}

void SettingsController::refresh() {
    every_.reset();
    pages_.clear();
    ++revision_;
}

void SettingsController::service() {
    steamLibraries_.service();
    artwork_.service();
    achievements_.service();
    plugins_.service(shownCategory() == PluginSettings::categoryId);
    const auto* shown = dynamic_cast<const SettingsScreen*>(navigator_.top());
    const auto now = std::chrono::steady_clock::now();
    if (shown != nullptr && shown->categoryId() == devicesPerformancePage &&
        now - readingsRead_ >= readingsEvery) {
        readingsRead_ = now;
        system_.readSensors();
    }
}

void SettingsController::changed() {
    preferences_.save();
    hooks_.applyLayout();
    refresh();
}

void SettingsController::showCategories() {
    const auto* root = dynamic_cast<const SettingsScreen*>(navigator_.top());
    if (root == nullptr) {
        // Pages and what is over them close; the root shows its categories.
        while (navigator_.active() &&
               dynamic_cast<const SettingsScreen*>(navigator_.top()) == nullptr) {
            navigator_.pop();
        }
        root = dynamic_cast<const SettingsScreen*>(navigator_.top());
    }
    if (root != nullptr && navigator_.focus(root->tabId())) {
        sounds_.play(audio::Effect::Navigation);
    }
}

void SettingsController::openLanImport() {
    show(std::string{LanSettings::categoryId}, {});
    if (std::optional<std::string> entry = lanRoms_.entry()) {
        openPage(*entry);
    }
}

void SettingsController::configure(const library::Folder& folder) {
    if (const auto* console = std::get_if<library::Console>(&folder)) {
        show(std::string{EmulatorSettings::categoryId}, {});
        openPage(LayerSettings::systemRowId(console->system));
        return;
    }
    const library::Source source = std::get<library::Launcher>(folder).source;
    if (source == library::Source::Remote) {
        show(std::string{LanSettings::categoryId}, {});
    } else if (source.info().plugin) {
        show(std::string{PluginSettings::categoryId}, {});
    } else if (source == library::Source::Steam) {
        openAlone(std::string{SteamLibrarySettings::categoryId});
    } else if (source == library::Source::Epic || source == library::Source::Gog) {
        openAlone(storePageOf(source));
    } else {
        show(std::string{libraryPageId}, std::string{GameFolderSettings::addId});
    }
}

void SettingsController::openNotifications() {
    openAlone(std::string{NotificationSettings::pageId});
}

void SettingsController::openAlone(const std::string& id) {
    reread();
    if (isOpen()) {
        dropScreens();
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<SettingsSubPage>(*this, chrome_, id));
}

void SettingsController::openPage(const std::string& id) {
    if (DevicesController* devices = devicesOf(id)) {
        devices->openPage(id);
        return;
    }
    if (std::optional<EditorContext> context = layers_.contextOf(id)) {
        const bool streaming = context->streaming;
        std::string title =
            streaming ? std::string{"Streaming"} : layered_.scopeName(context->scopes.back());
        // The streaming rows are one section: open on them, not on a list of one.
        navigator_.push(std::make_unique<LayeredEditor>(
            layered_, navigator_, chrome_, hooks_.search, std::move(*context), EditorLook::Page,
            std::move(title), EditorRows{},
            streaming ? std::string{settings::streamingSection} : std::string{}));
        return;
    }
    lanRoms_.opening(id);
    lanProfiles_.opening(id);
    navigator_.push(std::make_unique<SettingsSubPage>(*this, chrome_, id));
}

std::string SettingsController::pinVerb(const std::string& page, const std::string& row) {
    const std::vector<ui::SettingsRow>& rows = this->page(page).rows;
    const auto found = std::ranges::find(rows, row, &ui::SettingsRow::id);
    if (found == rows.end() || !QuickLayoutEditor::pinnable(*found)) {
        return {};
    }
    return quick_.pinned({page, row}) ? "Remove from Quick settings" : "Add to Quick settings";
}

void SettingsController::togglePin(const std::string& page, const std::string& row) {
    const std::vector<ui::SettingsRow>& rows = this->page(page).rows;
    const auto found = std::ranges::find(rows, row, &ui::SettingsRow::id);
    if (found == rows.end() || !QuickLayoutEditor::pinnable(*found)) {
        return;
    }
    const std::string label = found->label;
    const bool now = quick_.togglePin({page, row, label});
    hooks_.say(now ? label + " added to Quick settings" : label + " taken out of Quick settings",
               false);
}

void SettingsController::setLevel(const std::string& id, int level) {
    if (DevicesController* devices = devicesOf(id)) {
        devices->setLevel(id, level);
        markHolding(id);
        mark(devicesControllersPage);
        return;
    }
    if (shelf_.setLevel(id, level)) {
        refresh();
    } else if (id == keyboardSizeId) {
        preferences_.values().keyboard.size = settings::offeredKeyboardSize(level);
        changed();
    } else if (id == soundsId) {
        preferences_.values().interfaceVolume = settings::offeredInterfaceVolume(level);
        changed();
        // Heard at the new volume.
        sounds_.play(audio::Effect::Navigation);
    } else if (id == seeThroughId) {
        preferences_.values().keyboard.seeThrough = settings::offeredSeeThrough(level);
        changed();
    } else if (SystemControls::owns(id)) {
        system_.setLevel(id, level);
        markHolding(id);
    }
}

std::vector<SearchResult> SettingsController::results(std::string_view text) {
    std::vector<SearchResult> lines;
    for (SettingHit& hit : find(text)) {
        lines.push_back(SearchResult{.title = std::move(hit.label),
                                     .detail = std::move(hit.where),
                                     .setting = true,
                                     .category = std::move(hit.category),
                                     .row = std::move(hit.row),
                                     .pages = std::move(hit.pages)});
    }
    return lines;
}

void SettingsController::search() {
    if (!hooks_.search) {
        return;
    }
    hooks_.search(SearchScope{.placeholder = "Search Settings",
                              .find =
                                  [this](const std::string& text) {
                                      return results(text);
                                  },
                              .open =
                                  [this](const SearchResult& picked) {
                                      openAt(picked.category, picked.row, picked.pages);
                                  }});
}

void SettingsController::run(const std::string& id, int step) {
    if (DevicesController* devices = devicesOf(id)) {
        devices->run(id, step);
        markHolding(id);
        mark(devicesControllersPage);
        return;
    }
    if (id == updatesRowId) {
        hooks_.openUpdates();
        return;
    }
    if (id == InterfaceThemeSettings::getMoreId) {
        if (hooks_.openThemes) {
            hooks_.openThemes();
        }
        return;
    }
    if (shelf_.run(id, step)) {
        refresh();
        return;
    }
    if (id == keyboardId) {
        settings::Settings& v = preferences_.values();
        const auto from = static_cast<std::size_t>(v.keyboard.style);
        v.keyboard.style =
            input::allKeyboardStyles[around(from, step, input::allKeyboardStyles.size())];
        changed();
        return;
    }
    if (id == keyboardLanguageId) {
        std::optional<input::KeyboardLanguage>& language = preferences_.values().keyboard.language;
        const auto from = static_cast<std::size_t>(std::ranges::find(keyboardLanguages, language) -
                                                   keyboardLanguages.begin());
        language = keyboardLanguages[around(from, step, keyboardLanguages.size())];
        changed();
        return;
    }
    if (SystemControls::owns(id)) {
        system_.run(id, step);
        markHolding(id);
        return;
    }
    if (NotificationSettings::owns(id)) {
        notifications_.run(id, step);
        refresh();
        return;
    }
    if (agents_ != nullptr && AgentAccess::owns(id)) {
        agents_->run(id);
        refresh();
        return;
    }
    if (WiiRemoteSettings::owns(id)) {
        wiiRemotes_.run(id, step);
        return;
    }
    if (MappingEditor::owns(id)) {
        mappings_.runSetting(id, step);
        refresh();
        return;
    }
    if (ShortcutSettings::owns(id)) {
        shortcutPages_.run(id, step);
        refresh();
        return;
    }
    if (BrowserShortcuts::owns(id)) {
        browser_.run(id, step);
        refresh();
        return;
    }
    if (IntegrationSettings::owns(id)) {
        integrations_.run(id, step);
        refresh();
        return;
    }
    if (AchievementSettings::owns(id)) {
        achievements_.run(id, step);
        refresh();
        return;
    }
    if (ArtworkSettings::owns(id)) {
        artwork_.run(id, step);
        refresh();
        return;
    }
    if (InterfaceThemeSettings::owns(id)) {
        interfaceThemes_.run(id, step);
        refresh();
        return;
    }
    if (InterfaceSoundSettings::owns(id)) {
        interfaceSounds_.run(id, step);
        refresh();
        return;
    }
    if (LanSettings::owns(id)) {
        lan_.run(id, step);
        refresh();
        return;
    }
    if (OnlinePlay::owns(id)) {
        online_.run(id, step);
        refresh();
        return;
    }
    if (LanRoms::owns(id)) {
        if (step == 0) {
            lanRoms_.run(id);
        }
        return;
    }
    if (LanProfiles::owns(id)) {
        if (step == 0) {
            lanProfiles_.run(id);
        }
        return;
    }
    if (SaveSettings::owns(id)) {
        saves_.run(id, step);
        refresh();
        return;
    }
    if (ProfileSettings::owns(id)) {
        profiles_.run(id, step);
        refresh();
        return;
    }
    if (RomFolderSettings::owns(id)) {
        romFolders_.run(id, step);
        return;
    }
    if (GameFolderSettings::owns(id)) {
        gameFolders_.run(id, step);
        return;
    }
    if (EmulatorSettings::owns(id)) {
        emulators_.run(id, step);
    } else if (SteamLibrarySettings::owns(id)) {
        steamLibraries_.run(id, step);
    } else if (WineSettings::owns(id)) {
        wine_.run(id, step);
    } else if (PluginSettings::owns(id)) {
        plugins_.run(id, step);
    } else if (id == RomFolderSettings::addId || id == steamAddId ||
               id == GameFolderSettings::addId || id.starts_with(installStoreId)) {
        chooseFolder(id);
    } else if (id == heroPagesId) {
        preferences_.values().heroPages = !preferences_.values().heroPages;
        changed();
        return;
    } else if (id == wifiPercentId) {
        preferences_.values().wifiPercent = !preferences_.values().wifiPercent;
        changed();
        return;
    } else if (id == facePositionsId) {
        preferences_.values().facePositions = !preferences_.values().facePositions;
        changed();
        return;
    } else {
        runLibrary(id, step);
        return;
    }
    refresh();
}

void SettingsController::runLibrary(const std::string& id, int step) {
    settings::Settings& v = preferences_.values();
    if (id == hiddenId) {
        v.hidden = library::HiddenGames{};
    } else if (id == emulatorsId) {
        layers_.clearGamePicks();
        hooks_.reloadCatalog();
    } else if (id == steamResetId) {
        v.steamRoots.clear();
        hooks_.say("Steam is found automatically after a restart", false);
    } else {
        return;
    }
    changed();
}

void SettingsController::addRomFolder() {
    addRoot(std::string{RomFolderSettings::addId});
}

bool SettingsController::addRoms(const std::filesystem::path& path) {
    return romFolders_.addHolding(path);
}

void SettingsController::addGameFolder() {
    addRoot(std::string{GameFolderSettings::addId});
}

void SettingsController::chooseFolder(const std::string& id) {
    if (id == RomFolderSettings::addId || id == steamAddId || id == GameFolderSettings::addId) {
        addRoot(id);
    } else if (id == installDefaultId) {
        editInstallFolder("Default install folder", id);
    } else {
        for (const library::Source store : settings::installStores) {
            if (id == storeKeyOf(store)) {
                editInstallFolder(std::string{library::label(store)} + " install folder", id);
            }
        }
    }
}

void SettingsController::addRoot(const std::string& id) {
    const bool steam = id == steamAddId;
    const bool games = id == GameFolderSettings::addId;
    PathEditor::Request request;
    request.title = steam   ? "Add a Steam install folder"
                    : games ? "Add a game folder"
                            : "Add a ROM folder";
    request.start = defaults_.home;
    request.refusal = [steam, this](const fs::path& folder) {
        std::string refused = settings::refusal(folder, settings::Need::Read);
        if (refused.empty() && steam &&
            library::steam::Library::discover(defaults_.home, {folder}).roots().empty()) {
            refused = "that folder holds no Steam installation";
        }
        return refused;
    };
    request.done = [steam, games, this](const PathEditor::Choice& choice) {
        const std::optional<fs::path> folder = choice.path();
        if (!folder) {
            return;
        }
        if (!steam && !games) {
            romFolders_.add(*folder);
            return;
        }
        if (games) {
            gameFolders_.add(*folder);
            return;
        }
        std::vector<fs::path>& roots = preferences_.values().steamRoots;
        if (std::ranges::find(roots, *folder) == roots.end()) {
            roots.push_back(*folder);
        }
        hooks_.say("The Steam folder is saved. It takes effect after a restart.", false);
        changed();
    };
    paths_.begin(std::move(request));
}

void SettingsController::editInstallFolder(const std::string& title, const std::string& id) {
    settings::InstallFolders& folders = preferences_.values().installFolders;
    const bool general = id == installDefaultId;
    std::optional<library::Source> store;
    for (const library::Source candidate : settings::installStores) {
        if (id == storeKeyOf(candidate)) {
            store = candidate;
        }
    }
    const fs::path now = store ? folders.storeFolder(*store) : folders.defaultFolder();
    PathEditor::Request request;
    request.title = title;
    request.start = !now.empty() ? now : defaults_.home;
    request.clearLabel = general ? "Let each store choose" : "Follow the default";
    request.refusal = [](const fs::path& folder) {
        return settings::refusal(folder);
    };
    request.done = [store, this](const PathEditor::Choice& choice) {
        const std::optional<fs::path> folder = choice.path();
        settings::InstallFolders& chosen = preferences_.values().installFolders;
        if (store) {
            chosen.setStore(*store, folder.value_or(fs::path{}));
        } else {
            chosen.setDefault(folder.value_or(fs::path{}));
        }
        changed();
    };
    paths_.begin(std::move(request));
}

} // namespace opensu::app
