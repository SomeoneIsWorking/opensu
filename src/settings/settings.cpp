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
#include "lucent/log.h"

namespace opensu::settings {
namespace {

using json = nlohmann::json;

constexpr const char* libraryModeKey = "libraryMode";
constexpr const char* pinLibraryDockKey = "pinLibraryDock";
constexpr const char* embeddedRunnerKey = "embeddedRunner";
constexpr const char* iconSizeKey = "iconSize";
constexpr const char* sortKey = "sort";
constexpr const char* installedOnlyKey = "installedOnly";
constexpr const char* sourceKey = "source";
constexpr const char* hiddenKey = "hidden";
constexpr const char* lastPlayedKey = "lastPlayed";
constexpr const char* homeKey = "home";
constexpr const char* foldersKey = "folders";
constexpr const char* folderTabsKey = "folderTabs";
constexpr const char* versionsKey = "versions";
constexpr const char* homeModeKey = "homeMode";
constexpr const char* uiSoundsKey = "uiSounds";
constexpr const char* romFoldersKey = "romFolders";
constexpr const char* findRomFoldersKey = "findRomFolders";
constexpr const char* gameFoldersKey = "gameFolders";
constexpr const char* steamRootsKey = "steamRoots";
constexpr const char* uiScaleKey = "uiScale";
constexpr const char* portraitKey = "portrait";
constexpr const char* keyboardStyleKey = "keyboard";
constexpr const char* realWiiRemotesKey = "realWiiRemotes";
constexpr const char* ringLightColourKey = "ringLightColour";
constexpr const char* ringLightBrightnessKey = "ringLightBrightness";
constexpr const char* wiiPointerKey = "wiiPointer";
constexpr const char* padCalibrationsKey = "padCalibrations";
constexpr const char* triggerPullKey = "triggerPull";
/// Each stick's reach, left then right (`gamepad::PadCalibration::gates`).
constexpr std::array<const char*, 2> gateKeys{"leftGate", "rightGate"};
constexpr std::array<const char*, 4> wiiPointerEdges{"left", "right", "top", "bottom"};
constexpr const char* nightLightKey = "nightLight";
constexpr const char* quickSettingsKey = "quickSettings";
constexpr const char* consoleThemeKey = "consoleTheme";
constexpr const char* interfaceThemeKey = "interfaceTheme";
constexpr const char* lanNameKey = "lanName";
constexpr const char* streamMeterKey = "streamMeter";
constexpr const char* lanShareGamesKey = "lanShareGames";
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
constexpr const char* shortcutsKey = "shortcuts";
constexpr const char* shortcutKeysKey = "keys";
constexpr const char* shortcutPadsKey = "pads";
constexpr const char* installFoldersKey = "installFolders";
constexpr const char* defaultFolderKey = "default";
constexpr const char* pluginsKey = "plugins";
constexpr const char* enabledKey = "enabled";
constexpr const char* grantedKey = "granted";
constexpr const char* wineRunnerKey = "wineRunner";
constexpr const char* ownWinePrefixKey = "ownWinePrefix";
constexpr const char* windowsBuildKey = "windowsBuild";
constexpr const char* wineRunnerPinsKey = "wineRunnerPins";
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

    /// The calibrated pads: each pad's axes by evdev code, each `[low, rest, high]`, and its
    /// left trigger's pull on the left stick as `triggerPull`.
    void padCalibrations(const char* name, gamepad::PadCalibrations& out,
                         const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (!found->is_object()) {
            reject(name, *found, fallback);
            return;
        }
        for (const auto& [key, axes] : found->items()) {
            if (!axes.is_object()) {
                reject(name, axes, fallback);
                continue;
            }
            gamepad::PadCalibration calibration;
            for (const auto& [code, ends] : axes.items()) {
                if (const auto gate = std::ranges::find(gateKeys, code); gate != gateKeys.end()) {
                    const bool valid = ends.is_array() && ends.size() == gamepad::gateDirections &&
                                       std::ranges::all_of(ends, [](const json& reach) {
                                           return reach.is_number() && reach.get<double>() > 0.0 &&
                                                  reach.get<double>() < 2.0;
                                       });
                    if (valid) {
                        calibration.gates[static_cast<std::size_t>(gate - gateKeys.begin())] =
                            ends.get<gamepad::StickGate>();
                    } else {
                        reject(name, ends, fallback);
                    }
                    continue;
                }
                if (code == triggerPullKey) {
                    if (ends.is_number() && std::abs(ends.get<double>()) <= 1.0) {
                        calibration.triggerPullX = ends.get<float>();
                    } else {
                        reject(name, ends, fallback);
                    }
                    continue;
                }
                const bool valid = ends.is_array() && ends.size() == 3 &&
                                   std::ranges::all_of(ends,
                                                       [](const json& end) {
                                                           return end.is_number_integer();
                                                       }) &&
                                   code.size() == 1 && code[0] >= '0' && code[0] <= '5';
                if (!valid) {
                    reject(name, ends, fallback);
                    continue;
                }
                calibration.axes[static_cast<std::uint16_t>(code[0] - '0')] =
                    gamepad::AxisCalibration{ends[0].get<std::int32_t>(),
                                             ends[1].get<std::int32_t>(),
                                             ends[2].get<std::int32_t>()};
            }
            out[key] = std::move(calibration);
        }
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
                    into.items.push_back(QuickPin{pin[0].get<std::string>(),
                                                  pin[1].get<std::string>(),
                                                  pin[2].get<std::string>()});
                }
            }
        }
        return layout;
    }

    static bool isTexts(const json& value) {
        return value.is_array() && std::ranges::all_of(value, [](const json& item) {
                   return item.is_string();
               });
    }

    void pathsByName(const char* name, std::map<std::string, std::filesystem::path>& out,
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

    /// The shortcut lists in `name`, each entry tried against the table so a clash or an unknown
    /// key is reported and dropped.
    void shortcuts(const char* name, input::ShortcutOverrides& out) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        if (!found->is_object()) {
            reject(name, *found, "using the shipped shortcuts");
            return;
        }
        input::Shortcuts table;
        const json keys = found->value(shortcutKeysKey, json::object());
        const json pads = found->value(shortcutPadsKey, json::object());
        std::vector<std::string> refusals;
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
                                         .parent = text("parent"),
                                         .rule = text("rule")};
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

    void versionDefaults(const char* name, library::VersionDefaults& out,
                         const char* fallback) const {
        const auto found = document_.find(name);
        if (found == document_.end()) {
            return;
        }
        const json ids = found->is_object() ? found->value("default", json::array()) : json{};
        const bool strings = ids.is_array() && std::ranges::all_of(ids, [](const json& id) {
                                 return id.is_string();
                             });
        if (strings) {
            out = library::VersionDefaults{ids.get<std::set<std::string>>()};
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

Settings readDocument(const json& document, const std::string& file) {
    Settings settings;
    const Reader read{document, file};
    read.boolean(pinLibraryDockKey, settings.pinLibraryDock, "the dock stays pinned");
    read.integer(iconSizeKey, minIconSize, maxIconSize, settings.iconSize, "using the default");
    read.boolean(uiSoundsKey, settings.uiSounds, "the sounds play");
    read.boolean(embeddedRunnerKey, settings.embeddedRunner, "games keep their own window");
    read.paths(romFoldersKey, settings.romFolders, "using the discovered ROM folders");
    read.boolean(findRomFoldersKey, settings.findRomFolders, "ROM folders are looked for");
    read.paths(gameFoldersKey, settings.gameFolders, "with no games folders");
    read.paths(steamRootsKey, settings.steamRoots, "using the discovered Steam roots");
    read.installFolders(installFoldersKey, settings.installFolders,
                        "every store installs where it chooses");
    read.integer(uiScaleKey, minUiScale, maxUiScale, settings.uiScale, "using 100%");
    read.boolean(portraitKey, settings.portrait, "standing in landscape");
    read.boolean(realWiiRemotesKey, settings.realWiiRemotes, "Wii games play real remotes");
    read.pointerRange(wiiPointerKey, settings.wiiPointer, "the camera's whole view is the screen");
    read.padCalibrations(padCalibrationsKey, settings.padCalibrations,
                         "that pad reads as it reports");
    read.text(ringLightColourKey, settings.ringLightColour, "the ring lights are left alone");
    read.integer(ringLightBrightnessKey, 0, 100, settings.ringLightBrightness,
                 "at full brightness");
    std::string runner;
    read.text(wineRunnerKey, runner, "using the newest GE-Proton");
    settings.wineRunner = runner;
    read.pathsByName(wineRunnerPinsKey, settings.wineRunnerPins, "no game is pinned to a runner");
    read.boolean(keepGeProtonKey, settings.keepGeProtonCurrent, "keeping GE-Proton up to date");
    std::vector<std::string> ownPrefixes;
    read.texts(ownWinePrefixKey, ownPrefixes, "every game shares the Wine prefix");
    settings.ownWinePrefixes = library::wine::OwnPrefixes{{ownPrefixes.begin(), ownPrefixes.end()}};
    std::vector<std::string> windowsBuilds;
    read.texts(windowsBuildKey, windowsBuilds, "every game installs this system's own build");
    settings.windowsBuilds = {windowsBuilds.begin(), windowsBuilds.end()};
    read.shortcuts(shortcutsKey, settings.shortcuts);
    read.plugins(pluginsKey, settings.plugins);
    read.integrations(integrationsKey, settings.integrations);
    read.boolean(installedOnlyKey, settings.view.installedOnly, "showing every game");
    read.text(sourceKey, settings.view.source, "showing every source");
    std::vector<std::string> hidden;
    read.texts(hiddenKey, hidden, "no game is hidden");
    settings.hidden = library::HiddenGames{std::move(hidden)};
    read.homeChoices(homeKey, settings.home, "Home holds the installed games and consoles");
    read.folders(foldersKey, folderTabsKey, settings.folders, "no folders");
    read.versionDefaults(versionsKey, settings.versionDefaults,
                         "each game's default follows what is installed and played");
    library::PlayHistory::Entries played;
    read.times(lastPlayedKey, played, "no launch is remembered");
    settings.lastPlayed = library::PlayHistory{std::move(played)};

    std::string spelling;
    read.text(sortKey, spelling, "using the default");
    if (!spelling.empty()) {
        if (const std::optional<library::SortKey> sort = library::sortKeyOf(spelling)) {
            settings.view.sort = *sort;
        } else {
            lucent::warn("settings", "{}: {} is not a sort; using the default", file, spelling);
        }
    }
    std::string keyboardSpelling;
    read.text(keyboardStyleKey, keyboardSpelling, "using the daisy wheel");
    if (!keyboardSpelling.empty()) {
        if (const std::optional<input::KeyboardStyle> style =
                input::keyboardStyleOf(keyboardSpelling)) {
            settings.keyboardStyle = *style;
        } else {
            lucent::warn("settings", "{}: {} is not a keyboard; using the daisy wheel", file,
                         keyboardSpelling);
        }
    }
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
    read.text(consoleThemeKey, settings.consoleTheme, "showing the default console art theme");
    read.text(interfaceThemeKey, settings.interfaceTheme, "showing the default interface theme");
    // The default's id before it was named Glass.
    if (settings.interfaceTheme == "iisu") {
        settings.interfaceTheme.clear();
    }
    read.text(lanNameKey, settings.lanName, "going by the machine's name on the LAN");
    read.boolean(streamMeterKey, settings.streamMeter, "the stream meter shows");
    read.boolean(lanShareGamesKey, settings.lanShareGames, "sharing the games here on the LAN");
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
    const auto mode = document.find(libraryModeKey);
    if (mode == document.end()) {
        return settings;
    }
    const std::optional<library::LibraryMode> chosen =
        mode->is_string() ? library::libraryModeOf(mode->get<std::string>()) : std::nullopt;
    if (chosen) {
        settings.libraryMode = *chosen;
    } else {
        lucent::warn("settings", "{}: {} is not a Library mode; using Standard", file,
                     mode->dump());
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
                                 {"rule", folder.rule},
                                 {"games", folder.games},
                                 {"removed", folder.removed}});
    }
    json pins = json::object();
    for (const auto& [game, runner] : settings.wineRunnerPins) {
        pins[game] = runner.string();
    }
    json document{
        {libraryModeKey, std::string{library::key(settings.libraryMode)}},
        {pinLibraryDockKey, settings.pinLibraryDock},
        {embeddedRunnerKey, settings.embeddedRunner},
        {iconSizeKey, settings.iconSize},
        {sortKey, std::string{library::key(settings.view.sort)}},
        {installedOnlyKey, settings.view.installedOnly},
        {sourceKey, settings.view.source},
        {hiddenKey, settings.hidden.keys()},
        {homeKey, home},
        {foldersKey, playerFolders},
        {folderTabsKey, settings.folders.tabs()},
        {versionsKey, {{"default", settings.versionDefaults.ids()}}},
        {lastPlayedKey, settings.lastPlayed.entries()},
        {uiSoundsKey, settings.uiSounds},
        {romFoldersKey, listOf(settings.romFolders)},
        {findRomFoldersKey, settings.findRomFolders},
        {gameFoldersKey, listOf(settings.gameFolders)},
        {steamRootsKey, listOf(settings.steamRoots)},
        {installFoldersKey, folders},
        {uiScaleKey, settings.uiScale},
        {portraitKey, settings.portrait},
        {keyboardStyleKey, std::string{input::key(settings.keyboardStyle)}},
        {realWiiRemotesKey, settings.realWiiRemotes},
        {ringLightColourKey, settings.ringLightColour},
        {ringLightBrightnessKey, settings.ringLightBrightness},
        {nightLightKey, std::string{key(settings.nightLight)}},
        {consoleThemeKey, settings.consoleTheme},
        {interfaceThemeKey, settings.interfaceTheme},
        {lanNameKey, settings.lanName},
        {streamMeterKey, settings.streamMeter},
        {lanShareGamesKey, settings.lanShareGames},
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
        {wineRunnerKey, settings.wineRunner.string()},
        {ownWinePrefixKey, settings.ownWinePrefixes.ids()},
        {windowsBuildKey, settings.windowsBuilds},
        {wineRunnerPinsKey, pins},
        {keepGeProtonKey, settings.keepGeProtonCurrent},
        {shortcutsKey, {{shortcutKeysKey, shortcutKeys}, {shortcutPadsKey, shortcutPads}}}};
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
        json pads = json::object();
        for (const auto& [key, calibration] : settings.padCalibrations) {
            json axes = json::object();
            for (const auto& [code, axis] : calibration.axes) {
                axes[std::to_string(code)] = {axis.low, axis.rest, axis.high};
            }
            if (calibration.triggerPullX) {
                axes[triggerPullKey] = *calibration.triggerPullX;
            }
            for (std::size_t stick = 0; stick < gateKeys.size(); ++stick) {
                if (!calibration.gates[stick].empty()) {
                    axes[gateKeys[stick]] = calibration.gates[stick];
                }
            }
            pads[key] = std::move(axes);
        }
        document[padCalibrationsKey] = std::move(pads);
    }
    if (settings.interfaceSounds) {
        document[interfaceSoundsKey] = std::string{key(*settings.interfaceSounds)};
    }
    return document;
}

} // namespace

Store::Store(std::filesystem::path file) : file_{std::move(file)} {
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
    return readDocument(document, file_.string());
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

bool patch(Settings& settings, std::string_view changes, std::string& error) {
    const json wanted = json::parse(changes, nullptr, false);
    if (!wanted.is_object()) {
        error = "the body is not a JSON object of settings";
        return false;
    }
    json document = documentOf(settings);
    document.merge_patch(wanted);
    Settings next = readDocument(document, "the patch");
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

float uiScaleFactor(int percent) noexcept {
    return static_cast<float>(percent) / 100.0f;
}

int offeredUiScale(int percent) noexcept {
    const int steps =
        (std::clamp(percent, minUiScale, maxUiScale) - minUiScale + uiScaleStep / 2) / uiScaleStep;
    return minUiScale + steps * uiScaleStep;
}

} // namespace opensu::settings
