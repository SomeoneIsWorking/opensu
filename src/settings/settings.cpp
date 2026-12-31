#include "settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "keyboard_setting.hpp"
#include "lucent/log.h"
#include "pad_calibration_setting.hpp"

namespace opensu::settings {
namespace {

using json = nlohmann::json;

constexpr const char* pinLibraryDockKey = "pinLibraryDock";
constexpr const char* embeddedRunnerKey = "embeddedRunner";
constexpr const char* declinedLookPartsKey = "declinedLookParts";
constexpr const char* iconSizeKey = "iconSize";
constexpr const char* sortKey = "sort";
constexpr const char* installedFirstKey = "installedFirst";
constexpr const char* filterKey = "filter";
/// The filters that were before the one: "Installed games only" and the store.
constexpr const char* installedOnlyKey = "installedOnly";
constexpr const char* sourceKey = "source";
constexpr const char* hiddenKey = "hidden";
constexpr const char* lastPlayedKey = "lastPlayed";
constexpr const char* homeKey = "home";
constexpr const char* flatPagesKey = "flatPages";
constexpr const char* foldersKey = "folders";
constexpr const char* folderTabsKey = "folderTabs";
constexpr const char* versionsKey = "versions";
constexpr const char* homeModeKey = "homeMode";
constexpr const char* facePositionsKey = "facePositions";
constexpr const char* interfaceVolumeKey = "interfaceVolume";
/// The switch that was before the volume: off is read as 0.
constexpr const char* uiSoundsKey = "uiSounds";
constexpr const char* friendsShownAsKey = "friendsShownAs";
constexpr const char* messageNoticesKey = "messageNotices";
constexpr const char* doNotDisturbKey = "doNotDisturb";
constexpr const char* silencedFriendsKey = "silencedFriends";
constexpr const char* romFoldersKey = "romFolders";
constexpr const char* findRomFoldersKey = "findRomFolders";
constexpr const char* gameFoldersKey = "gameFolders";
constexpr const char* steamRootsKey = "steamRoots";
constexpr const char* uiScaleKey = "uiScale";
constexpr const char* portraitKey = "portrait";
constexpr const char* keepAwakeKey = "keepAwake";
constexpr const char* agentAccessKey = "agentAccess";
constexpr const char* powerProfileKey = "powerProfile";
constexpr const char* powerProfileOnBatteryKey = "powerProfileOnBattery";
constexpr const char* powerWattsKey = "powerCeilingWatts";
constexpr const char* powerCelsiusKey = "powerCeilingCelsius";
constexpr const char* powerWattsOnBatteryKey = "powerCeilingWattsOnBattery";
constexpr const char* powerCelsiusOnBatteryKey = "powerCeilingCelsiusOnBattery";
constexpr int mostCeilingWatts = 999;
constexpr int mostCeilingCelsius = 120;
constexpr const char* screenOffAfterKey = "screenOffAfter";
constexpr const char* realWiiRemotesKey = "realWiiRemotes";
constexpr const char* ringLightColourKey = "ringLightColour";
constexpr const char* ringLightBrightnessKey = "ringLightBrightness";
constexpr const char* wiiPointerKey = "wiiPointer";
constexpr std::array<const char*, 4> wiiPointerEdges{"left", "right", "top", "bottom"};
constexpr const char* nightLightKey = "nightLight";
constexpr const char* quickSettingsKey = "quickSettings";
constexpr const char* browserShortcutsKey = "browserShortcuts";
constexpr const char* consoleThemeKey = "consoleTheme";
constexpr const char* interfaceThemeKey = "interfaceTheme";
constexpr const char* lanNameKey = "lanName";
constexpr const char* streamMeterKey = "streamMeter";
constexpr const char* lanShareGamesKey = "lanShareGames";
constexpr const char* steadyWifiKey = "steadyWifi";
constexpr const char* rootHelperAskedKey = "rootHelperAsked";
constexpr const char* onlineStunServersKey = "onlineStunServers";
constexpr const char* onlineLobbyRelaysKey = "onlineLobbyRelays";
constexpr const char* onlineLobbyServerKey = "onlineLobbyServer";
constexpr const char* onlineZeroTierKey = "onlineZeroTier";
constexpr const char* onlineZeroTierRootsKey = "onlineZeroTierRoots";
constexpr const char* saveShareKey = "saveShare";
constexpr const char* saveShareFolderKey = "saveShareFolder";
constexpr const char* saveShareUrlKey = "saveShareUrl";
constexpr const char* saveShareUserKey = "saveShareUser";
constexpr const char* interfaceSoundsKey = "interfaceSounds";
constexpr const char* menuMusicKey = "menuMusic";
constexpr const char* gameColoursKey = "gameColours";
constexpr const char* darkModeKey = "darkMode";
constexpr const char* interfaceStylesKey = "interfaceStyles";
constexpr const char* formerStyleKey = "interfaceStyle";
constexpr const char* listSortKey = "listSort";
constexpr const char* coverBehindKey = "coverBehind";
constexpr const char* shortcutsKey = "shortcuts";
constexpr const char* shortcutKeysKey = "keys";
constexpr const char* shortcutPadsKey = "pads";
constexpr const char* shortcutChordButtonKey = "chordButton";
constexpr const char* shortcutGesturesKey = "gestures";
/// The spelling of no chord button, and of a gesture that does nothing.
constexpr std::string_view noShortcut = "none";
constexpr const char* installFoldersKey = "installFolders";
constexpr const char* defaultFolderKey = "default";
constexpr const char* pluginsKey = "plugins";
constexpr const char* enabledKey = "enabled";
constexpr const char* grantedKey = "granted";
constexpr const char* wineRunnerKey = "wineRunner";
constexpr const char* ownWinePrefixKey = "ownWinePrefix";
constexpr const char* windowsBuildKey = "windowsBuild";
constexpr const char* throughFumaroleKey = "throughFumarole";
constexpr const char* wineRunnerPinsKey = "wineRunnerPins";
constexpr const char* screenSinksKey = "screenSinks";
constexpr const char* screenUiScalesKey = "screenUiScales";
constexpr const char* screenModesKey = "screenModes";
constexpr const char* tvInputKey = "tvInput";
constexpr const char* tvFollowsKey = "tvFollows";
constexpr const char* tvVolumeKey = "tvVolume";
constexpr const char* keepGeProtonKey = "keepGeProtonCurrent";
constexpr const char* integrationsKey = "integrations";
constexpr const char* steamKey = "steam";
constexpr const char* steamKindKey = "steamKind";
constexpr const char* steamModeKey = "steamMode";
constexpr const char* steamPadsKey = "steamPads";
constexpr const char* epicKey = "epic";
constexpr const char* gogKey = "gog";
constexpr const char* standaloneEmulatorsKey = "emulators";
constexpr const char* luaPluginsKey = "plugins";
constexpr const char* lanKey = "lan";
constexpr const char* padOrderKey = "padOrder";
constexpr const char* padVibrationKey = "padVibration";
constexpr const char* padColoursKey = "padColours";
constexpr const char* heroPagesKey = "heroPages";
constexpr const char* wifiPercentKey = "wifiPercent";

/// Reads a file's fields, each on its own: one that is damaged is reported and keeps its default.
class Reader {
  public:
    Reader(const json& document, std::string file) : document_{document}, file_{std::move(file)} {
    }

    void boolean(const char* name, bool& out, const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (found->is_boolean()) {
            out = found->get<bool>();
        } else {
            reject(name, *found, fallback);
        }
    }

    void boolean(const char* name, std::optional<bool>& out, const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (found->is_boolean()) {
            out = found->get<bool>();
        } else {
            reject(name, *found, fallback);
        }
    }

    /// A Wii Remote's pointer range: an object of its four edges, each a number.
    void pointerRange(const char* name, std::optional<gamepad::WiiPointerRange>& out,
                      const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        const bool numbers =
            found->is_object() && std::ranges::all_of(wiiPointerEdges, [&](const char* edge) {
                return found->contains(edge) && found->at(edge).is_number();
            });
        if (!numbers) {
            reject(name, *found, fallback);
            return;
        }
        out = gamepad::WiiPointerRange{.left = found->at("left").get<float>(),
                                       .right = found->at("right").get<float>(),
                                       .top = found->at("top").get<float>(),
                                       .bottom = found->at("bottom").get<float>()};
    }

    /// The calibrated pads (`padCalibrationsIn`).
    void padCalibrations(gamepad::PadCalibrations& out, const char* fallback) const {
        const char* name = padCalibrationsKey.data();
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        out = padCalibrationsIn(*found, [&](const json& value) {
            reject(name, value, fallback);
        });
    }

    /// The pads in the player's order: a list of `{"pad", "at"}`.
    void padOrder(const char* name, gamepad::PadOrder& out, const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        const bool places = found->is_array() && std::ranges::all_of(*found, [](const json& place) {
                                return place.is_object() && place.contains("pad") &&
                                       place["pad"].is_string() && place.contains("at") &&
                                       place["at"].is_string();
                            });
        if (!places) {
            reject(name, *found, fallback);
            return;
        }
        for (const json& place : *found) {
            out.push_back(gamepad::PadPlace{.key = place["pad"].get<std::string>(),
                                            .id = place["at"].get<std::string>()});
        }
    }

    /// Whole numbers from `low` to `high` by name.
    void integersByName(const char* name, int low, int high, std::map<std::string, int>& out,
                        const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        const bool numbers =
            found->is_object() && std::ranges::all_of(*found, [low, high](const json& each) {
                return each.is_number_integer() && each >= low && each <= high;
            });
        if (!numbers) {
            reject(name, *found, fallback);
            return;
        }
        found->get_to(out);
    }

    void integer(const char* name, int low, int high, int& out, const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (found->is_number_integer() && found->get<long long>() >= low &&
            found->get<long long>() <= high) {
            out = found->get<int>();
        } else {
            reject(name, *found, fallback);
        }
    }

    void text(const char* name, std::string& out, const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (found->is_string()) {
            out = found->get<std::string>();
        } else {
            reject(name, *found, fallback);
        }
    }

    void soundSet(const char* name, std::optional<SoundSet>& out, const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        const std::optional<SoundSet> choice =
            found->is_string() ? soundSetOf(found->get<std::string>()) : std::nullopt;
        if (choice) {
            out = choice;
        } else {
            reject(name, *found, fallback);
        }
    }

    void texts(const char* name, std::vector<std::string>& out, const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (isTexts(*found)) {
            out = found->get<std::vector<std::string>>();
        } else {
            reject(name, *found, fallback);
        }
    }

    /// A list of strings that is there only when the file has it.
    void texts(const char* name, std::optional<std::vector<std::string>>& out,
               const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (isTexts(*found)) {
            out = found->get<std::vector<std::string>>();
        } else {
            reject(name, *found, fallback);
        }
    }

    /// The Quick settings layout; there only when the file has it.
    void quickLayout(const char* name, std::optional<QuickLayout>& out) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        std::optional<QuickLayout> layout = quickLayoutOf(*found);
        if (!layout) {
            reject(name, *found, "showing the default quick settings");
            return;
        }
        out = std::move(layout);
    }

    /// The page a pin saved as `row` of `page` is on now: through 0.7.2 Controls, Devices and Saves
    /// were pages of their own, and Appearance had the screen's rows.
    static std::string pageNow(const std::string& page, const std::string& row) {
        // Through 0.7.2 the rows about every controller stood with the connected ones.
        if (page == "controls" || page == "controllers") {
            const bool connected =
                row == "pads" || row == "disconnect" || row.starts_with("lights.");
            return connected ? "controllers" : "buttons";
        }
        if (page == "devices") {
            return row == "pads" || row == "disconnect" ? "controllers" : row;
        }
        if (page == "saves") {
            return "profiles";
        }
        const bool screen = row == "system.brightness" || row == "system.nightLight" ||
                            row == "system.scale" || row == "system.screen";
        return page == "appearance" && screen ? "display" : page;
    }

    /// `{"tabs": [{"icon", "game"?, "categories": [{"name", "items": [[page, row, label], …]}]}]}`.
    static std::optional<QuickLayout> quickLayoutOf(const json& value) {
        const auto text = [](const json& object, const char* key) {
            return object.is_object() && object.contains(key) && object[key].is_string();
        };
        const auto list = [](const json& object, const char* key) {
            return object.is_object() && object.contains(key) && object[key].is_array();
        };
        if (!list(value, "tabs")) {
            return std::nullopt;
        }
        QuickLayout layout;
        for (const json& tab : value["tabs"]) {
            if (!text(tab, "icon") || !list(tab, "categories")) {
                return std::nullopt;
            }
            if (tab.contains("game") && !tab["game"].is_boolean()) {
                return std::nullopt;
            }
            QuickTab& kept = layout.tabs.emplace_back(
                QuickTab{tab["icon"].get<std::string>(), {}, tab.value("game", false)});
            for (const json& category : tab["categories"]) {
                if (!text(category, "name") || !list(category, "items")) {
                    return std::nullopt;
                }
                QuickCategory& into = kept.categories.emplace_back(
                    QuickCategory{category["name"].get<std::string>(), {}});
                for (const json& pin : category["items"]) {
                    if (!pin.is_array() || pin.size() != 3 ||
                        !std::ranges::all_of(pin, &json::is_string)) {
                        return std::nullopt;
                    }
                    std::string row = pin[1].get<std::string>();
                    into.items.push_back(QuickPin{pageNow(pin[0].get<std::string>(), row), row,
                                                  pin[2].get<std::string>()});
                }
            }
        }
        return layout;
    }

    /// `[{"name", "address"}, …]`; there only when the file has it.
    void browserShortcuts(const char* name,
                          std::optional<std::vector<BrowserShortcut>>& out) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        const auto kept = [](const json& item) {
            return item.is_object() && item.contains("name") && item["name"].is_string() &&
                   item.contains("address") && item["address"].is_string();
        };
        if (!found->is_array() || !std::ranges::all_of(*found, kept)) {
            reject(name, *found, "keeping the default browser shortcuts");
            return;
        }
        out.emplace();
        for (const json& item : *found) {
            out->push_back({item["name"].get<std::string>(), item["address"].get<std::string>()});
        }
    }

    static bool isTexts(const json& value) {
        return value.is_array() && std::ranges::all_of(value, [](const json& item) {
                   return item.is_string();
               });
    }

    void pathsByName(const char* name, std::map<std::string, std::filesystem::path>& out,
                     const char* fallback) const {
        std::map<std::string, std::string> texts;
        textsByName(name, texts, fallback);
        out.insert(texts.begin(), texts.end());
    }

    void textsByName(const char* name, std::map<std::string, std::string>& out,
                     const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (!found->is_object() || !std::ranges::all_of(*found, [](const json& item) {
                return item.is_string();
            })) {
            reject(name, *found, fallback);
            return;
        }
        for (const auto& item : found->items()) {
            out[item.key()] = item.value().get<std::string>();
        }
    }

    void paths(const char* name, std::vector<std::filesystem::path>& out,
               const char* fallback) const {
        std::vector<std::string> listed;
        texts(name, listed, fallback);
        out.assign(listed.begin(), listed.end());
    }

    void installFolders(const char* name, InstallFolders& out, const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        bool strings = found->is_object();
        for (const auto& item : found->items()) {
            strings = strings && item.value().is_string();
        }
        if (!strings) {
            reject(name, *found, fallback);
            return;
        }
        out.setDefault(found->value(defaultFolderKey, std::string{}));
        for (const library::Source store : installStores) {
            out.setStore(store, found->value(library::key(store), std::string{}));
        }
    }

    /// The shortcut lists in `name`, each entry tried against the table of a machine whose chords
    /// start from `machineChordButton`, so a clash or an unknown key is reported and dropped.
    void shortcuts(const char* name, input::ShortcutOverrides& out,
                   gamepad::Button machineChordButton) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (!found->is_object()) {
            reject(name, *found, "using the shipped shortcuts");
            return;
        }
        input::ShortcutOverrides seed;
        std::vector<std::string> refusals;
        if (const auto chordButton = found->find(shortcutChordButtonKey);
            chordButton != found->end()) {
            const std::string spelling =
                chordButton->is_string() ? chordButton->get<std::string>() : std::string{};
            const gamepad::Button button = gamepad::buttonNamed(spelling);
            if (spelling == noShortcut || std::ranges::find(input::chordButtonChoices, button) !=
                                              input::chordButtonChoices.end()) {
                seed.chordButton = button;
            } else {
                refusals.push_back(std::string{shortcutChordButtonKey} +
                                   ": not a button chords can start from");
            }
        }
        input::Shortcuts table{seed, machineChordButton};
        const json keys = found->value(shortcutKeysKey, json::object());
        const json pads = found->value(shortcutPadsKey, json::object());
        const auto listed = [&refusals](const std::string& spelling, const json& entry) {
            const std::optional<input::Action> action = input::actionOf(spelling);
            if (!action) {
                refusals.push_back(spelling + ": no such action");
            } else if (!entry.is_array()) {
                refusals.push_back(spelling + ": needs a list");
            }
            return entry.is_array() ? action : std::nullopt;
        };
        // Every listed action is emptied first, so a key moved between two is not refused.
        for (const auto& [spelling, entry] : keys.items()) {
            if (const std::optional<input::Action> action = listed(spelling, entry)) {
                for (const input::Combo& combo : table.keysOf(*action)) {
                    table.removeKey(*action, combo);
                }
            }
        }
        for (const auto& [spelling, entry] : pads.items()) {
            if (const std::optional<input::Action> action = listed(spelling, entry)) {
                for (const input::PadChord& chord : table.chordsOf(*action)) {
                    table.removeChord(*action, chord);
                }
            }
        }
        for (const auto& [spelling, entry] : keys.items()) {
            const std::optional<input::Action> action = input::actionOf(spelling);
            if (!action || !entry.is_array()) {
                continue;
            }
            for (const json& key : entry) {
                std::string refused =
                    key.is_object() ? table.addKey(*action, input::Combo{key.value("key", 0),
                                                                         key.value("ctrl", false),
                                                                         key.value("shift", false)})
                                    : "needs a key";
                if (!refused.empty()) {
                    refusals.push_back(std::string{spelling}.append(": ").append(refused));
                }
            }
        }
        for (const auto& [spelling, entry] : pads.items()) {
            const std::optional<input::Action> action = input::actionOf(spelling);
            if (!action || !entry.is_array()) {
                continue;
            }
            for (const json& chord : entry) {
                const bool pair = chord.is_array() && chord.size() == 2 && chord[0].is_string() &&
                                  chord[1].is_string();
                std::string refused =
                    pair ? table.addChord(
                               *action,
                               input::PadChord{gamepad::buttonNamed(chord[0].get<std::string>()),
                                               gamepad::buttonNamed(chord[1].get<std::string>())})
                         : "needs [modifier, trigger]";
                if (!refused.empty()) {
                    refusals.push_back(std::string{spelling}.append(": ").append(refused));
                }
            }
        }
        const json gestures = found->value(shortcutGesturesKey, json::object());
        for (const auto& [spelling, entry] : gestures.items()) {
            const std::optional<input::Gesture> gesture = input::gestureSpelled(spelling);
            const std::string does = entry.is_string() ? entry.get<std::string>() : std::string{};
            const std::optional<input::Action> action = input::actionOf(does);
            std::string refused;
            if (!gesture) {
                refused = "no such gesture";
            } else if (!action && does != noShortcut) {
                refused = "no such action";
            } else {
                refused = table.setGesture(*gesture, action);
            }
            if (!refused.empty()) {
                refusals.push_back(std::string{spelling}.append(": ").append(refused));
            }
        }
        for (const std::string& refusal : refusals) {
            lucent::warn("settings", "{}: shortcut {}", file_, refusal);
        }
        out = table.overrides();
    }

    /// The strings in `list`, and whether it held only strings.
    static bool strings(const json& list, std::vector<std::string>& out) {
        if (!list.is_array()) {
            return false;
        }
        for (const json& each : list) {
            if (each.is_string()) {
                out.push_back(each.get<std::string>());
            }
        }
        return true;
    }

    void folders(const char* name, const char* tabsName, library::PlayerFolders& out,
                 const char* fallback) const {
        const auto found = document_.find(name);
        const auto tabsFound = document_.find(tabsName);
        std::optional<std::vector<std::string>> tabs;
        if (tabsFound != document_.end()) {
            tabs.emplace();
            if (!strings(*tabsFound, *tabs)) {
                reject(tabsName, *tabsFound, fallback);
                tabs.reset();
            }
        }
        if (found == document_.end()) {
            out = library::PlayerFolders{{}, std::move(tabs)};
            return;
        }
        std::vector<library::PlayerFolder> folders;
        bool valid = found->is_array();
        for (const json& each : valid ? *found : json::array()) {
            const auto text = [&each](const char* key) {
                const auto field = each.find(key);
                return field != each.end() && field->is_string() ? field->get<std::string>()
                                                                 : std::string{};
            };
            library::PlayerFolder folder{.id = text("id"),
                                         .name = text("name"),
                                         .icon = text("icon"),
                                         .parent = text("parent")};
            const std::string rule = text("rule");
            if (const auto filter = library::gameFilterOf(rule)) {
                folder.filter = *filter;
            } else {
                lucent::warn("settings", "{}: {} fills no folder; {} keeps the games put in it",
                             file_, rule, folder.name);
            }
            for (const auto& [key, list] :
                 {std::pair{"games", &folder.games}, std::pair{"removed", &folder.removed}}) {
                if (const auto field = each.find(key); field != each.end()) {
                    strings(*field, *list);
                }
            }
            if (folder.icon.empty()) {
                folder.icon = library::defaultFolderIcon;
            }
            valid = valid && each.is_object() && !folder.id.empty() && !folder.name.empty();
            folders.push_back(std::move(folder));
        }
        if (valid) {
            out = library::PlayerFolders{std::move(folders), std::move(tabs)};
        } else {
            reject(name, *found, fallback);
        }
    }

    void homeChoices(const char* name, library::HomeChoices& out, const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        library::HomeChoices::Entries entries;
        bool valid = found->is_object();
        for (const auto& item : found->items()) {
            const std::optional<library::HomeChoice> choice =
                item.value().is_string() ? library::homeChoiceOf(item.value().get<std::string>())
                                         : std::nullopt;
            valid = valid && choice.has_value();
            if (choice) {
                entries.emplace(item.key(), *choice);
            }
        }
        if (valid) {
            out = library::HomeChoices{std::move(entries)};
        } else {
            reject(name, *found, fallback);
        }
    }

    void versions(const char* name, library::VersionDefaults& defaults, library::PortPicks& ports,
                  const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        const json ids = found->is_object() ? found->value("default", json::array()) : json{};
        const bool strings = ids.is_array() && std::ranges::all_of(ids, [](const json& id) {
                                 return id.is_string();
                             });
        const json of = found->is_object() ? found->value("of", json::object()) : json{};
        const bool titles = of.is_object() && std::ranges::all_of(of, [](const json& title) {
                                return title.is_string();
                            });
        if (strings && titles) {
            defaults = library::VersionDefaults{ids.get<std::set<std::string>>()};
            ports = library::PortPicks{of.get<library::PortPicks::Titles>()};
        } else {
            reject(name, *found, fallback);
        }
    }

    void times(const char* name, library::PlayHistory::Entries& out, const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        bool numbers = found->is_object();
        for (const auto& item : found->items()) {
            numbers = numbers && item.value().is_number_integer();
        }
        if (numbers) {
            out = found->get<library::PlayHistory::Entries>();
        } else {
            reject(name, *found, fallback);
        }
    }

    void plugins(const char* name, std::map<std::string, PluginChoice>& out) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (!found->is_object()) {
            reject(name, *found, "every plugin keeps its default");
            return;
        }
        for (const auto& [id, entry] : found->items()) {
            const auto enabled = entry.is_object() ? entry.find(enabledKey) : entry.end();
            const auto granted = entry.is_object() ? entry.find(grantedKey) : entry.end();
            bool valid = entry.is_object() && enabled != entry.end() && enabled->is_boolean() &&
                         (granted == entry.end() || granted->is_array());
            if (valid && granted != entry.end()) {
                valid = std::ranges::all_of(*granted, [](const json& item) {
                    return item.is_string();
                });
            }
            if (!valid) {
                reject(name, entry, "the plugin keeps its default");
                continue;
            }
            PluginChoice choice{enabled->get<bool>(), {}};
            if (granted != entry.end()) {
                choice.granted = granted->get<std::vector<std::string>>();
            }
            out[id] = std::move(choice);
        }
    }

    /// The integration choices; a damaged entry is reported and leaves every integration off.
    void integrations(const char* name, IntegrationChoices& out) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        const char* fallback = "keeping it off";
        if (!found->is_object()) {
            reject(name, *found, "keeping every integration off");
            return;
        }
        IntegrationChoices choices;
        const Reader entry{*found, file_};
        entry.boolean(steamKey, choices.steam, fallback);
        entry.boolean(epicKey, choices.epic, fallback);
        entry.boolean(gogKey, choices.gog, fallback);
        entry.boolean(standaloneEmulatorsKey, choices.emulators, fallback);
        entry.boolean(luaPluginsKey, choices.plugins, fallback);
        entry.boolean(lanKey, choices.lan, fallback);
        std::string kind;
        entry.text(steamKindKey, kind, "using the Steam client");
        if (!kind.empty()) {
            choices.steamKind = steamKindOf(kind);
            if (!choices.steamKind) {
                lucent::warn("settings", "{}: {} is not a way to get Steam; using the Steam client",
                             file_, kind);
            }
        }
        std::string mode;
        entry.text(steamModeKey, mode, "using the default Steam mode");
        if (!mode.empty()) {
            choices.steamMode = steamModeOf(mode);
            if (!choices.steamMode) {
                lucent::warn("settings", "{}: {} is not a Steam mode; using the default", file_,
                             mode);
            }
        }
        std::string pads;
        entry.text(steamPadsKey, pads, "using the default Steam controllers");
        if (!pads.empty()) {
            choices.steamPads = steamPadsOf(pads);
            if (!choices.steamPads) {
                lucent::warn("settings",
                             "{}: {} is not a Steam controller choice; using the default", file_,
                             pads);
            }
        }
        out = choices;
    }

    void reject(const char* name, const json& value, const char* fallback) const {
        lucent::warn("settings", "{}: {} is not a valid {}; {}", file_, value.dump(), name,
                     fallback);
    }

  private:
    const json& document_;
    std::string file_;
};

Settings readDocument(const json& document, const std::string& file,
                      gamepad::Button machineChordButton) {
    Settings settings;
    const Reader read{document, file};
    read.boolean(pinLibraryDockKey, settings.pinLibraryDock, "the dock stays pinned");
    read.integer(iconSizeKey, minIconSize, maxIconSize, settings.iconSize, "using the default");
    read.boolean(heroPagesKey, settings.heroPages, "a game's page shows its cover");
    read.boolean(wifiPercentKey, settings.wifiPercent, "Wi-Fi shows its icon alone");
    read.boolean(facePositionsKey, settings.facePositions, "prompts show the letters");
    bool soundsOn = true;
    read.boolean(uiSoundsKey, soundsOn, "the sounds play");
    settings.interfaceVolume = soundsOn ? maxInterfaceVolume : 0;
    read.integer(interfaceVolumeKey, 0, maxInterfaceVolume, settings.interfaceVolume,
                 "the interface sounds play in full");
    read.text(friendsShownAsKey, settings.friendsShownAs, "invisible to friends");
    std::string messageNotices;
    read.text(messageNoticesKey, messageNotices, "messages are not notified");
    settings.messageNotices =
        messageNoticesChoiceOf(messageNotices).value_or(MessageNoticesChoice::Off);
    read.boolean(doNotDisturbKey, settings.doNotDisturb, "messages are notified");
    read.texts(silencedFriendsKey, settings.silencedFriends, "no friend is silenced");
    read.boolean(embeddedRunnerKey, settings.embeddedRunner, "games keep their own window");
    read.texts(declinedLookPartsKey, settings.declinedLookParts,
               "a launch asks for a look's missing parts");
    read.paths(romFoldersKey, settings.romFolders, "using the discovered ROM folders");
    read.boolean(findRomFoldersKey, settings.findRomFolders, "ROM folders are looked for");
    read.paths(gameFoldersKey, settings.gameFolders, "with no games folders");
    read.paths(steamRootsKey, settings.steamRoots, "using the discovered Steam roots");
    read.installFolders(installFoldersKey, settings.installFolders,
                        "every store installs where it chooses");
    read.integer(uiScaleKey, minUiScale, maxUiScale, settings.uiScale, "using 100%");
    read.boolean(portraitKey, settings.portrait, "standing in landscape");
    read.text(powerProfileKey, settings.powerProfile, "the machine's power profile is left alone");
    read.text(powerProfileOnBatteryKey, settings.powerProfileOnBattery,
              "the power profile is the same on battery");
    read.integer(powerWattsKey, 0, mostCeilingWatts, settings.powerCeiling.watts,
                 "up to all the machine takes");
    read.integer(powerCelsiusKey, 0, mostCeilingCelsius, settings.powerCeiling.celsius,
                 "with no temperature limit");
    read.integer(powerWattsOnBatteryKey, 0, mostCeilingWatts, settings.powerCeilingOnBattery.watts,
                 "up to all the machine takes");
    read.integer(powerCelsiusOnBatteryKey, 0, mostCeilingCelsius,
                 settings.powerCeilingOnBattery.celsius, "with no temperature limit");
    read.boolean(keepAwakeKey, settings.keepAwake, "the machine may sleep by itself");
    read.integer(tvInputKey, 0, tvInputs, settings.tvInput, "the input the TV says");
    read.boolean(tvFollowsKey, settings.tvFollows, "the TV stays on its input");
    read.boolean(tvVolumeKey, settings.tvVolume, "the volume buttons change the TV's volume");
    read.boolean(agentAccessKey, settings.agentAccess, "agents are allowed");
    read.integer(screenOffAfterKey, 0, longestScreenOffAfter, settings.screenOffAfter,
                 "using the default");
    read.boolean(realWiiRemotesKey, settings.realWiiRemotes, "Wii games play real remotes");
    read.pointerRange(wiiPointerKey, settings.wiiPointer, "the camera's whole view is the screen");
    read.padCalibrations(settings.padCalibrations, "that pad reads as it reports");
    read.padOrder(padOrderKey, settings.padOrder, "the pads stand as they connect");
    read.integersByName(padVibrationKey, 0, 100, settings.padVibration,
                        "every controller vibrates fully");
    read.textsByName(padColoursKey, settings.padColours, "no controller has a colour");
    read.text(ringLightColourKey, settings.ringLightColour, "the ring lights are left alone");
    read.integer(ringLightBrightnessKey, 0, 100, settings.ringLightBrightness,
                 "at full brightness");
    std::string runner;
    read.text(wineRunnerKey, runner, "using the newest GE-Proton");
    settings.wineRunner = runner;
    read.pathsByName(wineRunnerPinsKey, settings.wineRunnerPins, "no game is pinned to a runner");
    read.integersByName(screenUiScalesKey, minUiScale, maxUiScale, settings.screenUiScales,
                        "every screen has the same interface size");
    read.textsByName(screenSinksKey, settings.screenSinks, "every screen's sound follows it");
    read.textsByName(screenModesKey, settings.screenModes, "every screen has its own resolution");
    read.boolean(keepGeProtonKey, settings.keepGeProtonCurrent, "keeping GE-Proton up to date");
    std::vector<std::string> ownPrefixes;
    read.texts(ownWinePrefixKey, ownPrefixes, "every game shares the Wine prefix");
    settings.ownWinePrefixes = library::wine::OwnPrefixes{{ownPrefixes.begin(), ownPrefixes.end()}};
    std::vector<std::string> windowsBuilds;
    read.texts(windowsBuildKey, windowsBuilds, "this system's own build of every game plays first");
    settings.windowsBuilds = {windowsBuilds.begin(), windowsBuilds.end()};
    std::vector<std::string> throughFumarole;
    read.texts(throughFumaroleKey, throughFumarole, "every game Steam installed runs through it");
    settings.throughFumarole = {throughFumarole.begin(), throughFumarole.end()};
    read.shortcuts(shortcutsKey, settings.shortcuts, machineChordButton);
    read.plugins(pluginsKey, settings.plugins);
    read.integrations(integrationsKey, settings.integrations);
    read.boolean(installedFirstKey, settings.view.installedFirst, "installed games come first");
    bool installedOnly = false;
    read.boolean(installedOnlyKey, installedOnly, "showing every game");
    if (installedOnly) {
        settings.view.filter.where = library::Where::Here;
    }
    read.text(sourceKey, settings.view.filter.source, "showing every source");
    std::string filterText = library::spelling(settings.view.filter);
    read.text(filterKey, filterText, "showing every game");
    if (const auto filter = library::gameFilterOf(filterText)) {
        settings.view.filter = *filter;
    } else {
        lucent::warn("settings", "{}: {} is not a filter; showing every game", file, filterText);
        settings.view.filter = {};
    }
    std::vector<std::string> flat;
    read.texts(flatPagesKey, flat, "every page shows its folders");
    settings.view.flat = library::FlatPages{std::move(flat)};
    std::vector<std::string> hidden;
    read.texts(hiddenKey, hidden, "no game is hidden");
    settings.hidden = library::HiddenGames{std::move(hidden)};
    read.homeChoices(homeKey, settings.home, "Home holds the installed games and consoles");
    read.folders(foldersKey, folderTabsKey, settings.folders, "no folders");
    read.versions(versionsKey, settings.versionDefaults, settings.portPicks,
                  "each game's default follows what is installed and played");
    library::PlayHistory::Entries played;
    read.times(lastPlayedKey, played, "no launch is remembered");
    settings.lastPlayed = library::PlayHistory{std::move(played)};

    const auto sorted = [&read, &file](const char* key, library::SortKey& into) {
        std::string spelling;
        read.text(key, spelling, "using the default");
        if (spelling.empty()) {
            return;
        }
        if (const std::optional<library::SortKey> sort = library::sortKeyOf(spelling)) {
            into = *sort;
        } else {
            lucent::warn("settings", "{}: {} is not a sort; using the default", file, spelling);
        }
    };
    sorted(sortKey, settings.view.sort);
    sorted(listSortKey, settings.listSort);
    settings.keyboard = keyboardChoiceIn(document, file);
    std::string nightLightSpelling;
    read.text(nightLightKey, nightLightSpelling, "following the desktop");
    if (!nightLightSpelling.empty()) {
        if (const std::optional<NightLightChoice> choice = nightLightChoiceOf(nightLightSpelling)) {
            settings.nightLight = *choice;
        } else {
            lucent::warn("settings", "{}: {} is not a night light choice; following the desktop",
                         file, nightLightSpelling);
        }
    }
    read.quickLayout(quickSettingsKey, settings.quickSettings);
    read.browserShortcuts(browserShortcutsKey, settings.browserShortcuts);
    read.text(consoleThemeKey, settings.consoleTheme, "showing the default console art theme");
    read.text(interfaceThemeKey, settings.interfaceTheme, "showing the default interface theme");
    // The default's id before it was named Glass.
    if (settings.interfaceTheme == "iisu") {
        settings.interfaceTheme.clear();
    }
    read.boolean(darkModeKey, settings.darkMode, "showing the theme's own side");
    read.text(lanNameKey, settings.lanName, "going by the machine's name on the LAN");
    read.boolean(streamMeterKey, settings.streamMeter, "the stream meter shows");
    read.boolean(lanShareGamesKey, settings.lanShareGames, "sharing the games here on the LAN");
    read.boolean(steadyWifiKey, settings.steadyWifi, "Wi-Fi is kept steady");
    read.text(rootHelperAskedKey, settings.rootHelperAsked, "the root helper is asked for again");
    read.text(onlineStunServersKey, settings.onlineStunServers, "asking the default STUN servers");
    read.text(onlineLobbyRelaysKey, settings.onlineLobbyRelays, "listing on the default relays");
    read.text(onlineLobbyServerKey, settings.onlineLobbyServer, "listing on the relays");
    read.boolean(onlineZeroTierKey, settings.onlineZeroTier, "dialing over ZeroTier too");
    std::string rootsSpelling;
    read.text(onlineZeroTierRootsKey, rootsSpelling, "using ZeroTier's own roots");
    settings.onlineZeroTierRoots = rootsSpelling;
    std::string shareSpelling;
    read.text(saveShareKey, shareSpelling, "sharing saves only over the LAN");
    if (!shareSpelling.empty()) {
        if (const std::optional<SaveShareKind> kind = saveShareKindOf(shareSpelling)) {
            settings.saveShare = *kind;
        } else {
            lucent::warn("settings", "{}: {} is not a place to share saves; sharing none", file,
                         shareSpelling);
        }
    }
    std::string shareFolder;
    read.text(saveShareFolderKey, shareFolder, "no saves folder");
    settings.saveShareFolder = shareFolder;
    read.text(saveShareUrlKey, settings.saveShareUrl, "no WebDAV share");
    read.text(saveShareUserKey, settings.saveShareUser, "no WebDAV user");
    read.soundSet(interfaceSoundsKey, settings.interfaceSounds, "playing the theme's");
    read.boolean(menuMusicKey, settings.menuMusic, "no menu music");
    read.boolean(gameColoursKey, settings.gameColours, "taking the games' colours");
    std::string style;
    read.text(formerStyleKey, style, "showing the theme's interface style");
    // Another one, as "iisu" was, is no style the player picked.
    settings.formerStyle = config::interfaceStyleOf(style);
    std::map<std::string, std::string> styles;
    read.textsByName(interfaceStylesKey, styles, "showing each theme in its own interface style");
    for (const auto& [theme, spelling] : styles) {
        if (const std::optional<config::InterfaceStyle> known =
                config::interfaceStyleOf(spelling)) {
            settings.interfaceStyles.emplace(theme, *known);
        } else {
            lucent::warn("settings", "{}: {} is not an interface style; showing {} in its own",
                         file, spelling, theme);
        }
    }
    std::string behind{config::key(settings.coverBehind)};
    read.text(coverBehindKey, behind, "nothing behind covers");
    if (const std::optional<config::CoverBehind> known = config::coverBehindOf(behind)) {
        settings.coverBehind = *known;
    } else {
        lucent::warn("settings", "{}: {} is nothing to stand behind covers; leaving them plain",
                     file, behind);
    }
    std::string homeSpelling;
    read.text(homeModeKey, homeSpelling, "using the environment's");
    // Pages' spelling before it was named for what it shows.
    if (homeSpelling == "wiisu") {
        homeSpelling = config::key(config::HomeMode::Pages);
    }
    if (!homeSpelling.empty()) {
        settings.homeMode = config::homeModeOf(homeSpelling);
        if (!settings.homeMode) {
            lucent::warn("settings", "{}: {} is not a scroll mode; using the environment's", file,
                         homeSpelling);
        }
    }
    return settings;
}

json documentOf(const Settings& settings) {
    json folders = json::object();
    if (!settings.installFolders.defaultFolder().empty()) {
        folders[defaultFolderKey] = settings.installFolders.defaultFolder().string();
    }
    for (const library::Source store : installStores) {
        if (const std::filesystem::path own = settings.installFolders.storeFolder(store);
            !own.empty()) {
            folders[library::key(store)] = own.string();
        }
    }
    const auto listOf = [](const std::vector<std::filesystem::path>& paths) {
        json list = json::array();
        for (const std::filesystem::path& path : paths) {
            list.push_back(path.string());
        }
        return list;
    };
    json shortcutKeys = json::object();
    for (const auto& [action, combos] : settings.shortcuts.keys) {
        json list = json::array();
        for (const input::Combo& combo : combos) {
            list.push_back({{"key", combo.key}, {"ctrl", combo.ctrl}, {"shift", combo.shift}});
        }
        shortcutKeys[std::string{input::spelling(action)}] = std::move(list);
    }
    json shortcutPads = json::object();
    for (const auto& [action, chords] : settings.shortcuts.pads) {
        json list = json::array();
        for (const input::PadChord& chord : chords) {
            list.push_back(json::array({std::string{gamepad::name(chord.modifier)},
                                        std::string{gamepad::name(chord.trigger)}}));
        }
        shortcutPads[std::string{input::spelling(action)}] = std::move(list);
    }
    json shortcuts = {{shortcutKeysKey, shortcutKeys}, {shortcutPadsKey, shortcutPads}};
    if (const std::optional<gamepad::Button> button = settings.shortcuts.chordButton) {
        shortcuts[shortcutChordButtonKey] = *button == gamepad::Button::None
                                                ? std::string{noShortcut}
                                                : std::string{gamepad::name(*button)};
    }
    json gestures = json::object();
    for (const auto& [gesture, action] : settings.shortcuts.gestures) {
        gestures[std::string{input::spelling(gesture)}] =
            std::string{action ? input::spelling(*action) : noShortcut};
    }
    if (!gestures.empty()) {
        shortcuts[shortcutGesturesKey] = std::move(gestures);
    }
    json home = json::object();
    for (const auto& [item, choice] : settings.home.entries()) {
        home[item] = std::string{library::key(choice)};
    }
    json playerFolders = json::array();
    for (const library::PlayerFolder& folder : settings.folders.all()) {
        playerFolders.push_back({{"id", folder.id},
                                 {"name", folder.name},
                                 {"icon", folder.icon},
                                 {"parent", folder.parent},
                                 {"rule", library::spelling(folder.filter)},
                                 {"games", folder.games},
                                 {"removed", folder.removed}});
    }
    json pins = json::object();
    for (const auto& [game, runner] : settings.wineRunnerPins) {
        pins[game] = runner.string();
    }
    json document{
        {pinLibraryDockKey, settings.pinLibraryDock},
        {embeddedRunnerKey, settings.embeddedRunner},
        {declinedLookPartsKey, settings.declinedLookParts},
        {iconSizeKey, settings.iconSize},
        {sortKey, std::string{library::key(settings.view.sort)}},
        {installedFirstKey, settings.view.installedFirst},
        {filterKey, library::spelling(settings.view.filter)},
        {flatPagesKey, settings.view.flat.keys()},
        {hiddenKey, settings.hidden.keys()},
        {homeKey, home},
        {foldersKey, playerFolders},
        {folderTabsKey, settings.folders.tabs()},
        {versionsKey,
         {{"default", settings.versionDefaults.ids()}, {"of", settings.portPicks.titles()}}},
        {lastPlayedKey, settings.lastPlayed.entries()},
        {facePositionsKey, settings.facePositions},
        {heroPagesKey, settings.heroPages},
        {wifiPercentKey, settings.wifiPercent},
        {interfaceVolumeKey, settings.interfaceVolume},
        {friendsShownAsKey, settings.friendsShownAs},
        {messageNoticesKey, std::string{key(settings.messageNotices)}},
        {doNotDisturbKey, settings.doNotDisturb},
        {silencedFriendsKey, settings.silencedFriends},
        {romFoldersKey, listOf(settings.romFolders)},
        {findRomFoldersKey, settings.findRomFolders},
        {gameFoldersKey, listOf(settings.gameFolders)},
        {steamRootsKey, listOf(settings.steamRoots)},
        {installFoldersKey, folders},
        {uiScaleKey, settings.uiScale},
        {portraitKey, settings.portrait},
        {keepAwakeKey, settings.keepAwake},
        {tvInputKey, settings.tvInput},
        {tvFollowsKey, settings.tvFollows},
        {tvVolumeKey, settings.tvVolume},
        {agentAccessKey, settings.agentAccess},
        {powerProfileKey, settings.powerProfile},
        {powerProfileOnBatteryKey, settings.powerProfileOnBattery},
        {powerWattsKey, settings.powerCeiling.watts},
        {powerCelsiusKey, settings.powerCeiling.celsius},
        {powerWattsOnBatteryKey, settings.powerCeilingOnBattery.watts},
        {powerCelsiusOnBatteryKey, settings.powerCeilingOnBattery.celsius},
        {screenOffAfterKey, settings.screenOffAfter},
        {realWiiRemotesKey, settings.realWiiRemotes},
        {ringLightColourKey, settings.ringLightColour},
        {ringLightBrightnessKey, settings.ringLightBrightness},
        {nightLightKey, std::string{key(settings.nightLight)}},
        {consoleThemeKey, settings.consoleTheme},
        {interfaceThemeKey, settings.interfaceTheme},
        {lanNameKey, settings.lanName},
        {streamMeterKey, settings.streamMeter},
        {lanShareGamesKey, settings.lanShareGames},
        {steadyWifiKey, settings.steadyWifi},
        {rootHelperAskedKey, settings.rootHelperAsked},
        {onlineStunServersKey, settings.onlineStunServers},
        {onlineLobbyRelaysKey, settings.onlineLobbyRelays},
        {onlineLobbyServerKey, settings.onlineLobbyServer},
        {onlineZeroTierKey, settings.onlineZeroTier},
        {onlineZeroTierRootsKey, settings.onlineZeroTierRoots.string()},
        {saveShareKey, std::string{key(settings.saveShare)}},
        {saveShareFolderKey, settings.saveShareFolder.string()},
        {saveShareUrlKey, settings.saveShareUrl},
        {saveShareUserKey, settings.saveShareUser},
        {menuMusicKey, settings.menuMusic},
        {gameColoursKey, settings.gameColours},
        {listSortKey, std::string{library::key(settings.listSort)}},
        {coverBehindKey, std::string{config::key(settings.coverBehind)}},
        {wineRunnerKey, settings.wineRunner.string()},
        {ownWinePrefixKey, settings.ownWinePrefixes.ids()},
        {windowsBuildKey, settings.windowsBuilds},
        {throughFumaroleKey, settings.throughFumarole},
        {wineRunnerPinsKey, pins},
        {screenSinksKey, settings.screenSinks},
        {keepGeProtonKey, settings.keepGeProtonCurrent},
        {shortcutsKey, shortcuts}};
    putKeyboardChoice(document, settings.keyboard);
    json plugins = json::object();
    for (const auto& [id, choice] : settings.plugins) {
        plugins[id] = {{enabledKey, choice.enabled}, {grantedKey, choice.granted}};
    }
    document[pluginsKey] = plugins;
    const IntegrationChoices& chosen = settings.integrations;
    json integrations{{steamKey, chosen.steam},
                      {epicKey, chosen.epic},
                      {gogKey, chosen.gog},
                      {standaloneEmulatorsKey, chosen.emulators},
                      {luaPluginsKey, chosen.plugins},
                      {lanKey, chosen.lan}};
    if (chosen.steamKind) {
        integrations[steamKindKey] = std::string{key(*chosen.steamKind)};
    }
    if (chosen.steamMode) {
        integrations[steamModeKey] = std::string{key(*chosen.steamMode)};
    }
    if (chosen.steamPads) {
        integrations[steamPadsKey] = std::string{key(*chosen.steamPads)};
    }
    document[integrationsKey] = integrations;
    if (settings.quickSettings) {
        json tabs = json::array();
        for (const QuickTab& tab : settings.quickSettings->tabs) {
            json categories = json::array();
            for (const QuickCategory& category : tab.categories) {
                json items = json::array();
                for (const QuickPin& pin : category.items) {
                    items.push_back(json::array({pin.page, pin.row, pin.label}));
                }
                categories.push_back(json{{"name", category.name}, {"items", std::move(items)}});
            }
            json kept{{"icon", tab.icon}, {"categories", std::move(categories)}};
            if (tab.game) {
                kept["game"] = true;
            }
            tabs.push_back(std::move(kept));
        }
        document[quickSettingsKey] = json{{"tabs", std::move(tabs)}};
    }
    if (settings.browserShortcuts) {
        json kept = json::array();
        for (const BrowserShortcut& shortcut : *settings.browserShortcuts) {
            kept.push_back(json{{"name", shortcut.name}, {"address", shortcut.address}});
        }
        document[browserShortcutsKey] = std::move(kept);
    }
    for (const auto& [theme, picked] : settings.interfaceStyles) {
        document[interfaceStylesKey][theme] = std::string{config::key(picked)};
    }
    if (settings.darkMode) {
        document[darkModeKey] = *settings.darkMode;
    }
    if (settings.homeMode) {
        document[homeModeKey] = std::string{config::key(*settings.homeMode)};
    }
    if (const std::optional<gamepad::WiiPointerRange>& range = settings.wiiPointer) {
        document[wiiPointerKey] = {{"left", range->left},
                                   {"right", range->right},
                                   {"top", range->top},
                                   {"bottom", range->bottom}};
    }
    if (!settings.padCalibrations.empty()) {
        document[std::string{padCalibrationsKey}] = padCalibrationsJson(settings.padCalibrations);
    }
    if (!settings.padOrder.empty()) {
        json places = json::array();
        for (const gamepad::PadPlace& place : settings.padOrder) {
            places.push_back(json{{"pad", place.key}, {"at", place.id}});
        }
        document[padOrderKey] = std::move(places);
    }
    if (!settings.screenUiScales.empty()) {
        document[screenUiScalesKey] = settings.screenUiScales;
    }
    if (!settings.screenModes.empty()) {
        document[screenModesKey] = settings.screenModes;
    }
    if (!settings.padVibration.empty()) {
        document[padVibrationKey] = settings.padVibration;
    }
    if (!settings.padColours.empty()) {
        document[padColoursKey] = settings.padColours;
    }
    if (settings.interfaceSounds) {
        document[interfaceSoundsKey] = std::string{key(*settings.interfaceSounds)};
    }
    return document;
}

} // namespace

Store::Store(std::filesystem::path file, gamepad::Button machineChordButton)
    : file_{std::move(file)}, machineChordButton_{machineChordButton} {
}

Settings Store::load() const {
    Settings settings;
    std::ifstream in{file_, std::ios::binary};
    if (!in) {
        return settings;
    }
    const std::string text{std::istreambuf_iterator<char>{in}, {}};
    const json document = json::parse(text, nullptr, false);
    if (!document.is_object()) {
        lucent::warn("settings", "{} is not a settings file; using the defaults", file_.string());
        return settings;
    }
    return readDocument(document, file_.string(), machineChordButton_);
}

bool Store::save(const Settings& settings, std::string& error) const {
    return fileio::writeWhole(file_, documentOf(settings).dump(2) + "\n", error);
}

std::string toText(const Settings& settings) {
    return documentOf(settings).dump();
}

namespace {

// Whether `wanted`, given for `key` in a patch, reads back from `result`. An object only names
// the keys it changes (merge-patch), so only those are compared, at every level; null removes
// the key, which the reader then gives its default.
bool readsBack(const json& wanted, const json& result, const std::string& key) {
    if (wanted.is_null()) {
        return true;
    }
    if (!result.contains(key)) {
        return false;
    }
    const json& found = result[key];
    if (!wanted.is_object()) {
        return found == wanted;
    }
    return found.is_object() && std::ranges::all_of(wanted.items(), [&found](const auto& item) {
               return readsBack(item.value(), found, item.key());
           });
}

} // namespace

bool patch(Settings& settings, std::string_view changes, std::string& error,
           gamepad::Button machineChordButton) {
    const json wanted = json::parse(changes, nullptr, false);
    if (!wanted.is_object()) {
        error = "the body is not a JSON object of settings";
        return false;
    }
    json document = documentOf(settings);
    document.merge_patch(wanted);
    Settings next = readDocument(document, "the patch", machineChordButton);
    // The reader takes the default for a value it refuses, so a key that does not read back as
    // given was refused, and nothing is set.
    const json result = documentOf(next);
    for (const auto& [key, value] : wanted.items()) {
        if (!readsBack(value, result, key)) {
            error = key + " is not a setting or " + value.dump() + " is not one of its values";
            return false;
        }
    }
    settings = std::move(next);
    return true;
}

std::vector<BrowserShortcut> defaultBrowserShortcuts() {
    return {{"Search the web", "https://duckduckgo.com/?q={game}"},
            {"Search its wiki", "https://duckduckgo.com/?q={game}+wiki"},
            {"Store page", "{store}"}};
}

void Settings::addRomFolder(const std::filesystem::path& folder) {
    if (std::ranges::find(romFolders, folder) == romFolders.end()) {
        romFolders.push_back(folder);
    }
}

void Settings::removeRomFolder(const std::filesystem::path& folder) {
    if (std::erase(romFolders, folder) > 0 && romFolders.empty()) {
        findRomFolders = false;
    }
}

bool Settings::namesFolder(const std::filesystem::path& folder) const {
    const auto holds = [&folder](const std::vector<std::filesystem::path>& folders) {
        return std::ranges::find(folders, folder) != folders.end();
    };
    return holds(romFolders) || holds(gameFolders) || holds(steamRoots) ||
           saveShareFolder == folder || installFolders.defaultFolder() == folder ||
           std::ranges::any_of(installStores, [this, &folder](library::Source store) {
               return installFolders.storeFolder(store) == folder;
           });
}

void Settings::addGameFolder(const std::filesystem::path& folder) {
    if (std::ranges::find(gameFolders, folder) == gameFolders.end()) {
        gameFolders.push_back(folder);
    }
}

void Settings::removeGameFolder(const std::filesystem::path& folder) {
    std::erase(gameFolders, folder);
}

config::Config resolved(config::Config base, const Settings& settings) {
    if (settings.homeMode) {
        base.homeMode = settings.homeMode;
    }
    if (!settings.romFolders.empty()) {
        base.romRoots = settings.romFolders;
    }
    if (!settings.steamRoots.empty()) {
        base.steamRoots = settings.steamRoots;
    }
    base.findRomRoots = settings.findRomFolders;
    base.gameFolders = settings.gameFolders;
    return base;
}

namespace {

/// The sizes a setting offers, in percent.
struct OfferedSizes {
    int low;
    int high;
    int step;

    /// `percent` within them, on the nearest step.
    [[nodiscard]] constexpr int nearest(int percent) const noexcept {
        return low + (std::clamp(percent, low, high) - low + step / 2) / step * step;
    }
};

constexpr OfferedSizes uiScales{.low = minUiScale, .high = maxUiScale, .step = uiScaleStep};
constexpr OfferedSizes keyboardSizes{
    .low = input::minKeyboardSize, .high = input::maxKeyboardSize, .step = input::keyboardSizeStep};
constexpr OfferedSizes interfaceVolumes{
    .low = 0, .high = maxInterfaceVolume, .step = interfaceVolumeStep};
constexpr OfferedSizes seeThroughs{
    .low = input::minSeeThrough, .high = input::maxSeeThrough, .step = input::seeThroughStep};

} // namespace

float uiScaleFactor(int percent) noexcept {
    return static_cast<float>(percent) / 100.0f;
}

int offeredUiScale(int percent) noexcept {
    return uiScales.nearest(percent);
}

int offeredKeyboardSize(int percent) noexcept {
    return keyboardSizes.nearest(percent);
}

int offeredInterfaceVolume(int percent) noexcept {
    return interfaceVolumes.nearest(percent);
}

int offeredSeeThrough(int percent) noexcept {
    return seeThroughs.nearest(percent);
}

} // namespace opensu::settings
