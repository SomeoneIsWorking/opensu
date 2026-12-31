// The Settings screen's controller and the folder editor under it, with the real preferences on a
// scratch file: rows built from the saved settings, every change kept on disk, and the install
// folders refused when they are missing or not writable.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <unistd.h>

#include "audio/sdl_sound_player.hpp"
#include "audio/volume_backend.hpp"
#include "device_pages.hpp"
#include "devices_rig.hpp"
#include "folder_chooser_screen.hpp"
#include "gpu2d/ui/widgets.hpp"
#include "installs.hpp"
#include "keyboard_pad.hpp"
#include "library/add_game_offer.hpp"
#include "library/emulator_choice.hpp"
#include "mouse_mode.hpp"
#include "night_light.hpp"
#include "online/zero_tier.hpp"
#include "pad_owner.hpp"
#include "path_editor.hpp"
#include "player_files.hpp"
#include "player_profiles.hpp"
#include "plugin/plugin_catalogue.hpp"
#include "preferences.hpp"
#include "profiles/profile_book.hpp"
#include "settings_controller.hpp"
#include "settings_groups.hpp"
#include "settings_screen.hpp"
#include "shortcut_editor.hpp"
#include "support/fake_interface_text.hpp"
#include "support/fake_steam.hpp"
#include "support/fake_steam_gate.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "support/zip_fixture.hpp"
#include "ui/check.hpp"
#include "ui/entry_screen.hpp"
#include "ui/screen_images.hpp"
#include "volume_control.hpp"
#include "web_browser.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using gamepad::Button;
using test::expect;
using test::need;

struct Said {
    std::string text;
    bool error{};
};

/// A mixer in memory, so no test touches the real one.
class FakeMixer final : public audio::VolumeBackend {
  public:
    explicit FakeMixer(audio::VolumeState* state, std::vector<std::string>* log)
        : state_{state}, log_{log} {
    }
    [[nodiscard]] std::string_view name() const override {
        return "fake";
    }
    std::optional<audio::VolumeState> read() override {
        return *state_;
    }
    bool setPercent(int percent) override {
        state_->percent = percent;
        log_->push_back("volume " + std::to_string(percent));
        return true;
    }
    bool setMuted(bool muted) override {
        state_->muted = muted;
        log_->push_back(muted ? "mute" : "unmute");
        return true;
    }

    std::vector<audio::AudioDevice> sinks() override {
        return {};
    }
    bool setDefaultSink(const std::string&) override {
        return false;
    }

  private:
    audio::VolumeState* state_;
    std::vector<std::string>* log_;
};

struct Rig {
    explicit Rig(const fs::path& root, bool mixer = true, std::uint16_t steamPort = 1,
                 std::string browser = "true")
        : file{root / "config" / "settings.json"}, config{defaults(root)}, devTools{steamPort},
          preferences{settings::Store{file},
                      [this](const std::string& why) {
                          failures.push_back(why);
                      }},
          paths{screens.navigator, chrome, sounds},
          steamGridDbAccount{app::SteamGridDbAccount::Parts{
              secrets::SecretStore{config.configDir / "secrets", false}, steamGridDb, steamPort,
              steam::SteamGridDbSignIn::Timing{std::chrono::milliseconds{10},
                                               std::chrono::seconds{10}},
              std::move(browser),
              [this, steamPort]() -> launch::SteamGate* {
                  return steamPort == 1 ? nullptr : &steamGate;
              }}},
          artworkSettings{steamGridDbAccount, app::ArtworkSettings::Entry{screens.navigator, pad},
                          app::ArtworkSettings::Services{preferences, themes, sounds},
                          app::ArtworkSettings::Hooks{[this](const std::string& text, bool error) {
                                                          said.push_back({text, error});
                                                      },
                                                      [this] {
                                                          ++artworkRequests;
                                                      },
                                                      [this] {
                                                          ++consoleArtChanges;
                                                      }}},
          retroAchievements{secrets::SecretStore{config.configDir / "secrets", false}, {}},
          achievementSettings{
              app::AchievementSettings::Parts{.account = retroAchievements,
                                              .navigator = screens.navigator,
                                              .keyboard = pad,
                                              .sounds = sounds,
                                              .say =
                                                  [this](const std::string& text, bool error) {
                                                      said.push_back({text, error});
                                                  }}},
          interfaceThemeSettings{preferences, fs::path{OPENSU_ASSETS_DIR} / "interface-themes",
                                 config.home / "interface-themes",
                                 [this] {
                                     ++themeChanges;
                                 }},
          interfaceSoundSettings{preferences, themes.iisu(), interfaceThemeSettings,
                                 [this] {
                                     ++soundChanges;
                                 }},
          volume{mixer ? std::unique_ptr<audio::VolumeBackend>{std::make_unique<FakeMixer>(
                             &mixerState, &mixerLog)}
                       : nullptr,
                 app::VolumeControl::Hooks{[this](const audio::VolumeState& state) {
                                               shown.push_back(state);
                                           },
                                           [this](const std::string& text, bool error) {
                                               said.push_back({text, error});
                                           }}},
          shortcutEditor{shortcuts, preferences,
                         [this](const std::string& text, bool error) {
                             said.push_back({text, error});
                         },
                         [this] {
                             ++chordChanges;
                         }},
          shelf{preferences,
                {[this] {
                     ++applied;
                 },
                 [] {
                     return library::FilterChoices{.sources = {{"launcher:epic", "Epic"}}};
                 },
                 [](const library::GameFilter&) {
                 },
                 [this] {
                     return interfaceThemeSettings.style();
                 },
                 [this] {
                     return interfaceThemeSettings.styles();
                 },
                 [this](config::InterfaceStyle style) {
                     interfaceThemeSettings.pickStyle(style);
                 },
                 [this] {
                     return interfaceThemeSettings.homeMode(std::nullopt);
                 },
                 [] {
                     return ui::PreviewArt{};
                 }}},
          controller{screens.navigator,
                     chrome,
                     app::SettingsController::Services{paths,
                                                       shortcutEditor,
                                                       emulatorSettings,
                                                       layerSettings,
                                                       layered,
                                                       steamLibrarySettings,
                                                       pluginSettings,
                                                       shortcutSettings,
                                                       browserShortcuts,
                                                       mappings,
                                                       wine,
                                                       integrationSettings,
                                                       artworkSettings,
                                                       achievementSettings,
                                                       interfaceSoundSettings,
                                                       interfaceThemeSettings,
                                                       lanSettings,
                                                       lanRoms,
                                                       lanProfiles,
                                                       online,
                                                       saveSettings,
                                                       profileSettings,
                                                       shelf,
                                                       wiiRemotes,
                                                       quick,
                                                       &agentAccess,
                                                       notifications,
                                                       quickLayout,
                                                       inForce,
                                                       images},
                     sounds,
                     preferences,
                     config,
                     {.applyLayout =
                          [this] {
                              ++applied;
                          },
                      .reloadCatalog =
                          [] {
                          },
                      .storeFolders =
                          [this] {
                              return app::Installs::ownFolders(
                                  config, steamLibrarySettings.defaultLibrary(), inForce.current());
                          },
                      .say =
                          [this](const std::string& text, bool error) {
                              said.push_back({text, error});
                          },
                      .libraryFoldersChanged =
                          [this] {
                              ++romFolderChanges;
                          },
                      .overGuide =
                          [] {
                              return false;
                          },
                      .openUpdates =
                          [this] {
                              ++updatesOpened;
                          },
                      .updatesSummary =
                          [] {
                              return std::string{"Nothing to update"};
                          },
                      .updatesCover =
                          [] {
                              return std::string{"Games and emulators"};
                          },
                      .search =
                          [this](app::SearchScope opened) {
                              scope = std::move(opened);
                          },
                      .devices =
                          [this] {
                              return devices != nullptr ? &devices->controller : nullptr;
                          },
                      .openThemes = {},
                      .themeUpdates = {}}} {
        preferences.values().interfaceStyles["backlit"] = config::InterfaceStyle::Tiles;
        controller.follow(preferences.observed());
        controller.follow(inForce.observed());
        controller.follow(gameSettings.observed());
        controller.follow(mappings.observed());
        controller.follow(mouse.observed());
        controller.follow(players.observed());
        controller.follow(lan.observed());
        controller.follow(lanRoms.listings());
        controller.follow(lanProfiles.listings());
        controller.follow(shortcutEditor.target());
        controller.follow(wiiRemotes.corner());
        controller.follow(saveSettings.entered());
        controller.follow(downloads.observed());
        controller.follow(plugins.observed());
        controller.follow(runners.observed());
        controller.follow(wine.found());
        controller.follow(artworkSettings.status());
        controller.follow(achievementSettings.status());
        controller.follow(steamLibrarySettings.listed());
        controller.follow(lights.helper(), app::devicesControllersPage);
        controller.follow(volume.system().observed(), app::devicesAudioPage);
        screens.navigator.setKeyboard([this] {
            pad.open();
        });
        screens.frame();
    }

    static library::roms::EmulatorSearch downloadsIn(const fs::path& dir) {
        library::roms::EmulatorSearch search;
        search.downloads = dir;
        return search;
    }

    static config::Config defaults(const fs::path& root) {
        config::Config config;
        config.home = root / "home";
        // This machine's own ROM folders are no part of a test.
        config.findRomRoots = false;
        config.configDir = root / "config";
        config.dataDir = root / "data";
        config.cacheDir = root / "cache";
        config.assetsDir = root / "assets";
        config.xdgDataHome = root / "xdg-data";
        config.xdgCacheHome = root / "xdg-cache";
        config.xdgConfigHome = root / "xdg-config";
        config.legendaryConfigDir = root / "legendary";
        return config;
    }

    /// A button on the screen, then the next frame.
    void act(Button button) {
        controller.act(button);
        frame();
    }
    /// Picks the option `step` places from the focused choice's, through the list A opens.
    void pick(int step) {
        act(Button::A);
        for (int i = 0; i < std::abs(step); ++i) {
            act(step > 0 ? Button::Down : Button::Up);
        }
        act(Button::A);
    }
    /// A frame of the loop: the stack laid out, the keyboard following the focus.
    void frame() {
        players.service();
        screens.frame();
        pad.follow(false);
    }
    /// The text field `id` on the top screen, or null.
    [[nodiscard]] const gpu2d::ui::TextField* field(const std::string& id) {
        return dynamic_cast<const gpu2d::ui::TextField*>(screens.navigator.find(id));
    }
    /// Replaces what the focused field holds with `text` from the physical keyboard, and presses
    /// Enter.
    void typeAndSubmit(const std::string& text) {
        const gpu2d::ui::TextField* shown = field(screens.navigator.focused());
        expect(shown != nullptr, "a field has the focus");
        for (std::size_t left = shown->text().size(); left > 0; --left) {
            screens.navigator.act(gpu2d::ui::Action::Erase);
        }
        screens.navigator.text(text);
        screens.navigator.act(gpu2d::ui::Action::Submit);
        frame();
    }
    /// Focuses the tab of the category called `label`, which chooses it, and goes into its rows.
    /// Onto the rows of the page `label`, through its group when it is in one.
    void enter(const std::string& label) {
        for (const ui::SettingsCategory& page : controller.everyPage()) {
            if (const app::SettingsGroup* group = app::settingsGroupOf(page.id);
                group != nullptr && page.label == label) {
                const std::string id = page.id;
                enter(std::string{group->label});
                focus(id);
                act(Button::A);
                return;
            }
        }
        std::string id;
        for (const ui::SettingsCategory& category : controller.categories()) {
            if (category.label == label) {
                id = category.id;
            }
        }
        expect(!id.empty(), "a category with that label exists");
        expect(screens.navigator.focus("categories/" + id), "its tab takes the focus");
        screens.frame();
        act(Button::Right);
    }
    /// Configure on `source`'s Library tile.
    void configure(library::Source source) {
        controller.configure(library::Launcher{.source = source});
        frame();
    }
    /// Focuses the widget `id` on the top screen.
    void focus(const std::string& id) {
        expect(screens.navigator.focus(id), ("the row " + id + " takes the focus").c_str());
        screens.frame();
    }
    /// The id of the top screen, or empty with none open.
    [[nodiscard]] std::string top() const {
        const gpu2d::ui::Screen* screen = screens.navigator.top();
        return screen == nullptr ? std::string{} : screen->id();
    }
    [[nodiscard]] std::string focused() const {
        return screens.navigator.focused();
    }
    /// The category or page the topmost Settings screen shows.
    [[nodiscard]] std::string pageId() const {
        const std::vector<const gpu2d::ui::Screen*> open = screens.navigator.screens();
        for (auto at = open.rbegin(); at != open.rend(); ++at) {
            if ((*at)->overlay()) {
                continue;
            }
            if (const auto* root = dynamic_cast<const app::SettingsScreen*>(*at)) {
                return root->tabId().substr(std::string_view{"categories/"}.size());
            }
            return (*at)->id();
        }
        return {};
    }
    /// The rows of the category or page shown.
    [[nodiscard]] std::vector<ui::SettingsRow> rows() {
        return controller.page(pageId()).rows;
    }
    [[nodiscard]] ui::SettingsRow rowOf(const std::string& id) {
        for (const ui::SettingsRow& row : controller.page(pageId()).rows) {
            if (row.id == id) {
                return row;
            }
        }
        test::fail(("a row " + id + " exists").c_str());
    }
    /// Every integration on, as the pages these checks read need them.
    static app::Preferences& everyIntegration(app::Preferences& preferences) {
        preferences.values().integrations = settings::IntegrationChoices{.steam = true,
                                                                         .steamMode = std::nullopt,
                                                                         .epic = true,
                                                                         .gog = true,
                                                                         .emulators = true,
                                                                         .plugins = true};
        return preferences;
    }

    [[nodiscard]] settings::Settings onDisk() const {
        return settings::Store{file}.load();
    }

    fs::path file;
    config::Config config;
    audio::SdlSoundPlayer sounds;
    std::vector<std::string> failures;
    std::vector<Said> said;
    /// How often the catalog was told the ROM folders changed.
    int romFolderChanges{0};
    int updatesOpened{0};
    /// What the last search was opened on.
    std::optional<app::SearchScope> scope;
    steam::DevTools devTools;
    std::vector<library::steam::LibraryFolder> recorded;
    app::Preferences preferences;
    app::IntegrationsInForce inForce{everyIntegration(preferences), false,
                                     [] {
                                         return false;
                                     },
                                     [] {
                                         return true;
                                     },
                                     false};
    test::InterfaceRig screens;
    gpu2d::ImageLoader loader;
    ui::IconAtlas icons{{}, loader};
    ui::ScreenImages images{loader, icons};
    int steamSwitches = 0;
    app::IntegrationSettings integrationSettings{inForce, screens.navigator,
                                                 [] {
                                                 },
                                                 [this] {
                                                     ++steamSwitches;
                                                 }};
    const ui::Chrome chrome{.width = 1280.0f};
    ui::OnScreenKeyboard keyboard;
    ui::TouchKeyboard touchKeyboard;
    input::LastDevice device;
    app::KeyboardPad pad{keyboard, touchKeyboard, screens.navigator, device, sounds};
    steam::Libraries steamLibraries{devTools};
    app::PathEditor paths;
    /// SteamGridDB with no API behind it: these checks keep and forget keys, never fetch.
    artwork::SteamGridDb steamGridDb{"http://127.0.0.1:1/api/v2"};
    /// The client Connect signs in with; a desktop Steam unless a test says otherwise.
    test::FakeSteamGate steamGate;
    app::SteamGridDbAccount steamGridDbAccount;
    /// Console art themes from folders a test fills in.
    artwork::ConsoleThemes themes{config.home / "shipped-themes", config.home / "user-themes"};
    app::ArtworkSettings artworkSettings;
    app::RetroAchievementsAccount retroAchievements;
    app::AchievementSettings achievementSettings;
    app::InterfaceThemeSettings interfaceThemeSettings;
    app::InterfaceSoundSettings interfaceSoundSettings;
    audio::VolumeState mixerState{40, false};
    std::vector<std::string> mixerLog;
    std::vector<audio::VolumeState> shown;
    input::Shortcuts shortcuts;
    app::VolumeControl volume;
    app::ShortcutEditor shortcutEditor;
    app::EmulatorDownloads downloads{
        library::roms::EmulatorSetup{
            .catalog = library::roms::EmulatorCatalog::shipped(OPENSU_ASSETS_DIR, config.home),
            .search = downloadsIn(config.dataDir / "emulators"),
            .overrides = {},
            .cacheDir = {}},
        app::EmulatorDownloads::Hooks{[this](const std::string& text, bool error) {
                                          said.push_back({text, error});
                                      },
                                      [] {
                                      },
                                      [] {
                                          return false;
                                      }}};
    app::GameSettings gameSettings{
        settings::GameSettingsStore{file.parent_path() / settings::gameSettingsFile}, file,
        [this](const std::string& why) {
            failures.push_back(why);
        }};
    app::EmulatorSettings emulatorSettings{
        downloads, preferences,
        app::EmulatorSettings::Hooks{[this](const std::string& text, bool error) {
            said.push_back({text, error});
        }}};
    app::GamePresentation presentation{gameSettings, nullptr, [] {
                                           return std::optional<fs::path>{};
                                       }};
    app::RetroSession retro{config.cacheDir / "run"};
    app::LayeredSettings layered{
        app::LayeredSettings::Sources{gameSettings,
                                      [this]() -> const library::roms::Emulators& {
                                          return emulatorSettings.found();
                                      },
                                      downloads.shaderPack(), downloads.presets(), presentation,
                                      retro,
                                      app::CoreOptionStore{config.cacheDir / "core-options"}},
        app::LayeredSettings::Hooks{[](const std::string&) {
                                        return std::optional<library::Game>{};
                                    },
                                    []() -> const library::Game* {
                                        return nullptr;
                                    },
                                    [] {
                                    },
                                    [] {
                                    },
                                    [this](const std::string& text, bool error) {
                                        said.push_back({text, error});
                                    },
                                    [](const library::roms::PresetGaps&) {
                                    }}};
    app::LayerSettings layerSettings{gameSettings,
                                     [this]() -> const library::roms::Emulators& {
                                         return emulatorSettings.found();
                                     },
                                     layered};
    app::SteamLibrarySettings steamLibrarySettings{
        app::SteamLibrarySettings::Sources{steamLibraries,
                                           [this] {
                                               return steamReady;
                                           },
                                           [this] {
                                               return recorded;
                                           }},
        paths, config.home,
        app::SteamLibrarySettings::Hooks{[this](const std::string& text, bool error) {
            said.push_back({text, error});
        }}};
    app::PluginService plugins{
        config, preferences, true,
        app::PluginService::Hooks{[this](const std::string& text, bool error) {
                                      said.push_back({text, error});
                                  },
                                  [] {
                                  },
                                  {}}};
    /// Nothing answers there: no plugins are offered.
    catalogue::Downloads pluginDownloads{{.folder = config.dataDir / "plugins",
                                          .index = config.dataDir / "plugins.json",
                                          .repository = "http://127.0.0.1:9",
                                          .kind = plugin::pluginKind(),
                                          .check = plugin::readied}};
    app::PluginSettings pluginSettings{plugins, pluginDownloads, screens.navigator,
                                       sounds,  config.home,     {}};
    app::ShortcutSettings shortcutSettings{shortcutEditor, shortcuts};
    /// The game in front, which the browser's shortcuts are filled for, and what they opened.
    std::optional<library::Game> playing;
    std::vector<std::string> opened;
    app::BrowserShortcuts browserShortcuts{
        preferences, screens.navigator, pad, sounds,
        app::BrowserShortcuts::Hooks{.game =
                                         [this] {
                                             return playing ? &*playing : nullptr;
                                         },
                                     .offered =
                                         [] {
                                             return true;
                                         },
                                     .open =
                                         [this](const std::string& address, std::string&) {
                                             opened.push_back(address);
                                             return true;
                                         },
                                     .changed =
                                         [this] {
                                             controller.refresh();
                                         },
                                     .say =
                                         [this](const std::string& text, bool error) {
                                             said.push_back({text, error});
                                         }}};
    app::PlayerFiles playerFiles{{.config = config.configDir,
                                  .data = config.dataDir,
                                  .state = config.dataDir / "state",
                                  .saves = config.dataDir / "saves"}};
    app::PlayerProfiles players{playerFiles, config.dataDir / "saves"};
    profiles::ProfileBook& profiles = players.book();
    app::SaveSharing sharing{
        save_sync::SaveSync::Setup{.versionsFile = config.configDir / "save-sync.json",
                                   .backups = config.configDir,
                                   .staging = config.configDir / "incoming",
                                   .runnerSaves = config.savesDir,
                                   .inUse = {},
                                   .changed = {},
                                   .seatOf = {}},
        app::SaveSharing::Clouds{
            .stateDir = config.configDir, .dataDir = config.configDir, .winePrefix = {}},
        secrets::SecretStore{config.configDir / "secrets", false}, profiles};
    app::LanService lan{app::LanService::Places{
                            .bookFile = config.configDir / "lan.json",
                            .lockFile = config.configDir / "lan.lock",
                            .secrets = secrets::SecretStore{config.configDir / "secrets", false},
                            .coverCache = config.cacheDir / "lan",
                            .port = 0,
                            .saves = sharing.engine(),
                            .profiles = profiles,
                            .roms = {}},
                        preferences,
                        screens.navigator,
                        sounds,
                        std::make_shared<lan::RemoteLibrary>(),
                        false,
                        app::LanService::Hooks{.say =
                                                   [](const std::string&, bool) {
                                                   },
                                               .remoteChanged =
                                                   [] {
                                                   },
                                               .romsChanged = {},
                                               .play = {},
                                               .playStatus = {},
                                               .close = {},
                                               .invited = {},
                                               .portInvited = {},
                                               .batteryLow = {},
                                               .joinAsked = {},
                                               .joinAnswered = {},
                                               .launchAsked = {},
                                               .launchAnswered = {},
                                               .fileAsked = {},
                                               .fileStepped = {},
                                               .frameGenModules = {},
                                               .logins = {},
                                               .heard = {}}};
    app::LanSettings lanSettings{lan, preferences, screens.navigator, pad, sounds, true};
    app::LanRoms lanRoms{
        lan, paths, std::shared_ptr<const library::roms::RomTree>{library::roms::openRomTree()},
        config.home,
        app::LanRoms::Hooks{.say =
                                [this](const std::string& text, bool error) {
                                    said.push_back({text, error});
                                },
                            .romFolders = {},
                            .addRomFolder = {},
                            .bios = {},
                            .biosToShare = {},
                            .biosFolder = {},
                            .reloadCatalog = {},
                            .takesCopy = {},
                            .installing =
                                [](const library::Game&) {
                                    return true;
                                },
                            .copyFolder = {},
                            .adopt = {}}};
    app::NetplayRun netplayRun{{}, {}};
    app::OnlinePlay online{screens.navigator, screens.text, sounds, netplayRun, pad,
                           preferences,       {},           {}};
    app::LanProfiles lanProfiles{
        lan,
        profiles,
        sharing.engine(),
        screens.navigator,
        sounds,
        app::LanProfiles::Hooks{.say =
                                    [this](const std::string& text, bool error) {
                                        said.push_back({text, error});
                                    },
                                .become =
                                    [](const std::string& /*id*/, const std::string& /*theirs*/,
                                       const std::string& /*peer*/, std::string& error) {
                                        error = "no profile is linked here";
                                        return false;
                                    }}};
    app::SaveSettings saveSettings{app::SaveSettings::Services{.sharing = sharing,
                                                               .preferences = preferences,
                                                               .paths = paths,
                                                               .navigator = screens.navigator,
                                                               .keyboard = pad,
                                                               .sounds = sounds},
                                   secrets::SecretStore{config.configDir / "secrets", false}};
    app::ProfileSettings profileSettings{
        profiles, screens.navigator, pad, sounds,
        app::ProfileSettings::Hooks{
            .say =
                [this](const std::string& text, bool error) {
                    said.push_back({text, error});
                },
            .play =
                [this](const std::string& id) {
                    std::string error;
                    static_cast<void>(profiles.activate(id, error));
                },
            .peerName =
                [this](const std::string& peerId) {
                    return lan.peerName(peerId);
                },
            .unlink =
                [this](const std::string& profileId, const std::string& peerId) {
                    lanProfiles.unlink(profileId, peerId);
                }}};
    ui::MappingPage mappingPage;
    app::MouseMode mouse;
    app::MappingEditor mappings{
        mappingPage,
        settings::MappingStore{config.configDir / settings::mappingsFile},
        sounds,
        shortcuts,
        shortcutEditor,
        app::MappingEditor::Hooks{[this](const std::string& text, bool error) {
                                      said.push_back({text, error});
                                  },
                                  [] {
                                  },
                                  [] {
                                      return std::vector<app::MappingEditor::Emulator>{
                                          {"pcsx2", "PCSX2"}, {"mgba", "mGBA"}};
                                  },
                                  [](const settings::Layer& level) {
                                      return level.id;
                                  },
                                  {},
                                  {},
                                  {},
                                  [this] {
                                      return std::optional{mouse.on("game", input::ButtonMap{})};
                                  }}};
    app::WineRunners runners{config.dataDir,
                             {},
                             "",
                             false,
                             app::WineRunners::Hooks{.say =
                                                         [](const std::string&, bool) {
                                                         },
                                                     .changed =
                                                         [] {
                                                         },
                                                     .wanted =
                                                         [] {
                                                             return false;
                                                         },
                                                     .keepCurrent =
                                                         [] {
                                                             return true;
                                                         },
                                                     .inUse =
                                                         [] {
                                                             return app::WineRunners::InUse{};
                                                         },
                                                     .gameRunning =
                                                         [] {
                                                             return false;
                                                         }}};
    app::WineSettings wine{preferences, config, inForce.current(), runners,
                           app::WineSettings::Hooks{.say =
                                                        [](const std::string&, bool) {
                                                        },
                                                    .games =
                                                        [] {
                                                            return std::vector<library::Game>{};
                                                        },
                                                    .gameRunning =
                                                        [] {
                                                            return false;
                                                        }}};
    app::ShelfOptions shelf;
    /// A hidden run's pads: none linked, no bar.
    std::unique_ptr<gamepad::PadSource> pads{
        gamepad::openPadSource(app::PadOwner::padsFor(OPENSU_TEST_SCRATCH, true))};
    app::WiiRemoteSettings wiiRemotes{preferences, *pads};
    app::BrightnessControl brightness{nullptr};
    app::RingLightSettings lights{preferences, std::nullopt, nullptr, {}};
    app::SystemControls quick{
        app::SystemControls::Services{.volume = volume,
                                      .brightness = brightness,
                                      .powerProfiles = nullptr,
                                      .sensors = nullptr,
                                      .preferences = preferences,
                                      .lights = lights,
                                      .nightLight = app::nightLightSupported(),
                                      .blocksSleep = false,
                                      .turnsScreenOff = false,
                                      .loginSession = false,
                                      .onCharger = {},
                                      .shownScreen =
                                          [] {
                                              return app::SizedScreen{};
                                          }},
        {.applyLayout =
             [this] {
                 ++applied;
             },
         .refused =
             [this](const std::string& text) {
                 said.push_back({text, true});
             },
         .allowRootHelper = {}}};
    app::AgentAccess agentAccess{preferences, nullptr, {}};
    app::NotificationSettings notifications{preferences, [] {
                                                return true;
                                            }};
    app::QuickLayoutEditor quickLayout{preferences};
    /// What is connected; none unless a test says otherwise.
    test::DevicesRig* devices{nullptr};
    app::SettingsController controller;
    bool steamReady{false};
    int applied{0};
    int chordChanges{0};
    int artworkRequests{0};
    int consoleArtChanges{0};
    int soundChanges{0};
    int themeChanges{0};
};

/// The Steam page's rows of the client's libraries, past its mode and controllers.
std::vector<ui::SettingsRow> libraryRows(Rig& rig) {
    std::vector<ui::SettingsRow> rows;
    for (const ui::SettingsRow& row : rig.rows()) {
        if (row.id.starts_with("steamLibraries.")) {
            rows.push_back(row);
        }
    }
    return rows;
}

/// With an integration off its pages and rows are gone; added, they come back at once, its own
/// settings on its own page.
void pagesFollowTheIntegrations(const fs::path& root) {
    Rig rig{root / "integrations"};
    rig.inForce.choose(settings::IntegrationChoices{});
    rig.controller.open();
    std::vector<std::string> names;
    for (const ui::SettingsCategory& category : rig.controller.categories()) {
        names.push_back(category.label);
    }
    const std::vector<std::string> expected{"Appearance",    "Library", "Network",
                                            "Devices",       "Display", "Audio",
                                            "Game settings", "Runners", "System"};
    expect(names == expected,
           "no Integrations page, and no Steam, Wine or Plugins with their integrations off");
    rig.enter("Library");
    expect(std::ranges::none_of(rig.rows(),
                                [](const ui::SettingsRow& row) {
                                    return row.id.starts_with("steam.");
                                }),
           "no Steam folders on the Library page");
    rig.controller.showCategories();
    rig.enter("Emulators");
    expect(rig.rows().front().id != "integrations.remove.emulators",
           "no Remove while standalone emulators are not added");
    rig.controller.close();

    rig.inForce.choose(settings::IntegrationChoices{.steam = true, .emulators = true});
    rig.controller.open();
    const auto& categories = rig.controller.categories();
    expect(std::ranges::none_of(categories,
                                [](const ui::SettingsCategory& category) {
                                    return category.label == "Steam";
                                }),
           "Settings has no Steam page, added or not");
    rig.controller.close();
    rig.configure(library::Source::Steam);
    expect(rig.top() == "steamLibraries" && rig.controller.isOpen() &&
               rig.rowOf("install.Steam").kind == ui::RowKind::Folder,
           "Configure on Steam's tile opens its page by itself, its install folder on it");
    if (rig.inForce.modesOffered().size() > 1) {
        expect(rig.rowOf("integrations.steamMode").value == "Normal", "its mode heads its page");
    }
    if (!rig.inForce.modesOffered().empty()) {
        expect(rig.rows().front().id == "integrations.steamKind" &&
                   rig.rows().front().value == "Steam client",
               "first what Steam's games come through");
        rig.focus("integrations.steamKind");
        rig.act(Button::A);
        expect(rig.steamSwitches == 1, "which asks again when picked");
    }
    rig.configure(library::Source::Epic);
    expect(rig.top() == "store.Epic" && rig.rows().size() == 1 &&
               rig.rowOf("install.Epic").kind == ui::RowKind::Folder,
           "Configure on Epic's tile opens Epic's own page, its install folder, not Wine");
    rig.act(Button::B);
    expect(!rig.controller.isOpen(), "Back closes it, back to the Library");
    rig.controller.open();
    rig.enter("Emulators");
    expect(rig.rows().front().id == "integrations.remove.emulators",
           "Remove heads the page of an integration with no Library tile");
    rig.focus("integrations.remove.emulators");
    rig.act(Button::A);
    expect(rig.top() == "dialog" && rig.onDisk().integrations.emulators, "Remove asks first");
    rig.focus("dialog/1");
    rig.act(Button::A);
    expect(!rig.onDisk().integrations.emulators && rig.onDisk().integrations.steam,
           "confirmed, that integration alone is off and kept");
}

/// With LAN play on, Settings has a Streaming page that opens every game's streaming rows.
void streamingHasItsOwnPage(const fs::path& root) {
    Rig rig{root / "streaming"};
    rig.inForce.choose(settings::IntegrationChoices{.lan = true});
    rig.controller.open();
    expect(std::ranges::any_of(rig.controller.everyPage(),
                               [](const ui::SettingsCategory& category) {
                                   return category.label == "Streaming";
                               }),
           "LAN play brings a Streaming page");
    rig.enter("Streaming");
    rig.focus("layers.open.streaming");
    rig.act(Button::A);
    const gpu2d::ui::Screen* editor = rig.screens.navigator.top();
    expect(editor != nullptr && editor->title() == "Streaming" &&
               rig.focused().find("remote.priority") != std::string::npos,
           "it opens on Stream priority, under its own title");
    rig.act(Button::B);
    expect(rig.preferences.values().steadyWifi, "Wi-Fi is kept steady without being told to");
    rig.focus("lan.steadyWifi");
    rig.act(Button::A);
    expect(!rig.preferences.values().steadyWifi, "and the page turns it off");
}

/// Network, Devices and Runners hold the pages that belong together: named on the entry, opened
/// from it or straight away, Back leading to the entry and then to the list.
void groupsHoldTheirPages(const fs::path& root) {
    Rig rig{root / "groups"};
    test::DevicesRig devices{rig.screens.navigator, rig.sounds, true, true};
    rig.devices = &devices;
    rig.controller.open();
    for (const std::string group : {"network", "devices", "runners", "system"}) {
        const std::vector<ui::SettingsRow>& rows = rig.controller.page(group).rows;
        expect(!rows.empty() && std::ranges::all_of(rows,
                                                    [](const ui::SettingsRow& row) {
                                                        return row.kind == ui::RowKind::Page &&
                                                               row.icon.has_value();
                                                    }),
               "each group holds pages with their icons");
    }
    // Pages inside one with rows of its own stand after its first section.
    const std::vector<ui::SettingsRow>& library = rig.controller.page("library").rows;
    const auto installs = std::ranges::find(library, "installs", &ui::SettingsRow::id);
    expect(installs != library.end() && installs[1].id == "artwork" &&
               installs[-1].kind == ui::RowKind::Heading &&
               std::ranges::count(library.begin(), installs, ui::RowKind::Heading,
                                  &ui::SettingsRow::kind) == 2 &&
               installs[2].kind == ui::RowKind::Heading,
           "Library's own settings come first, then its pages, then its folders");
    expect(rig.controller.page("games").rows.back().id == "achievements",
           "Achievements after the game settings");
    const app::SettingHit saves = rig.controller.find("saves").front();
    expect(saves.category == "profiles" && saves.row == "saves.share" && saves.label == "Saves" &&
               saves.where == "Settings › System › Profiles and saves",
           "Saves is found as a section of the profiles' page");

    rig.enter("Wi-Fi");
    expect(rig.top() == "wifi" && rig.controller.category() == "Network › Wi-Fi" &&
               rig.controller.shownCategory() == "wifi",
           "A on a page's name opens it over its group");
    rig.act(Button::B);
    expect(rig.top() == "settings" && rig.focused() == "wifi" &&
               rig.controller.shownCategory() == "network",
           "Back leads to the group, on the page's row");
    rig.act(Button::B);
    expect(rig.focused() == "categories/network", "then to the list");
    rig.act(Button::B);
    expect(!rig.controller.isOpen(), "then out");

    rig.controller.openAt("buttons", "keyboardSize");
    rig.frame();
    expect(rig.controller.category() == "Devices › Buttons and shortcuts" &&
               rig.focused() == "keyboardSize",
           "a row in a group's page is opened straight away");
    rig.act(Button::B);
    expect(rig.controller.category() == "Devices" && rig.focused() == "buttons",
           "with the group under it");

    const std::vector<app::SettingHit> wine = rig.controller.find("wine");
    expect(!wine.empty() && wine.front().category == "wine" && wine.front().row.empty() &&
               wine.front().where == "Settings › Runners",
           "a search names the page and where it is");
    const app::SettingHit size = rig.controller.find("keyboard size").front();
    expect(size.where == "Settings › Devices › Buttons and shortcuts" && size.category == "buttons",
           "and a row on it");
    expect(rig.controller.find("runners").front().category == "runners", "and the group itself");
}

/// A network that comes or a pad plugged in changes its own page alone, under the focus.
void aDeviceChangeIsItsPagesOwn(const fs::path& root) {
    Rig rig{root / "devices"};
    test::DevicesRig devices{rig.screens.navigator, rig.sounds, true, true};
    rig.devices = &devices;
    devices.changed = [&rig](const std::string& page) {
        rig.controller.mark(page);
    };
    rig.controller.follow(devices.wifi.observed(), app::devicesWifiPage);
    rig.controller.follow(devices.bluetooth.observed(), app::devicesBluetoothPage);
    const auto show = [&](const std::string& page) {
        rig.controller.openCategory(page);
        rig.frame();
        devices.show(rig.controller.shownCategory());
        rig.frame();
    };
    show("wifi");
    rig.focus("wifi:Attic");
    const std::uint64_t library = rig.controller.revision("library");
    const std::uint64_t wifi = rig.controller.revision("wifi");
    host::WifiNetwork street = devices.radioWifi.state.networks.back();
    street.ssid = "Street";
    devices.radioWifi.state.networks.push_back(street);
    devices.wifi.readSoon();
    devices.settle();
    rig.frame();
    expect(rig.rowOf("wifi:Street").label == "Street" && rig.focused() == "wifi:Attic",
           "a new network shows, and the focus stays on its row");
    expect(rig.controller.revision("wifi") != wifi && rig.controller.revision("library") == library,
           "Wi-Fi alone is built again");

    show("controllers");
    rig.focus("buttons");
    rig.frame();
    const std::uint64_t controllers = rig.controller.revision("controllers");
    const std::uint64_t others = rig.controller.revision("library");
    devices.later();
    expect(rig.controller.revision("controllers") == controllers,
           "a look that finds nothing new builds nothing");
    devices.pads.push_back({"/dev/input/event6", "Second Pad", "bb", "Second Pad bb"});
    devices.later();
    rig.frame();
    expect(rig.controller.revision("controllers") != controllers && rig.focused() == "buttons",
           "a pad plugged in shows, and the focus stays on its row");
    expect(rig.controller.revision("library") == others, "Library is not built again");

    show("library");
    const std::uint64_t shown = rig.controller.revision("library");
    devices.pads.clear();
    devices.later();
    rig.controller.mark(app::devicesControllersPage);
    expect(rig.controller.revision("library") == shown, "nor while it is the page shown");
}

/// Back on the tabs closes Settings: there is nothing staged to ask about.
void leavingJustCloses(const fs::path& root) {
    Rig rig{root / "leave"};
    rig.controller.open();
    rig.act(Button::B);
    expect(!rig.controller.isOpen(), "Back on the tabs just closes");
}

void findNamesCategoriesAndRows(const fs::path& root) {
    Rig rig{root / "find"};
    const std::vector<app::SettingHit> appearance = rig.controller.find("appear");
    expect(!appearance.empty() && appearance.front().category == "appearance" &&
               appearance.front().row.empty() && appearance.front().where == "Settings",
           "a category is found by its name");
    const std::vector<app::SettingHit> controls = rig.controller.find("controls");
    expect(!controls.empty() && controls.front().category == "buttons" &&
               controls.front().label == "Buttons and shortcuts",
           "and by the name it had");
    const std::vector<app::SettingHit> size = rig.controller.find("interface size");
    expect(size.size() == 1 && size.front().where == "Settings › Display",
           "the interface size is in one place");
    const std::vector<app::SettingHit> scroll = rig.controller.find("HOME LAYOUT");
    expect(!scroll.empty() && scroll.front().label == "Home layout" &&
               scroll.front().category == "appearance" &&
               scroll.front().where == "Settings › Appearance",
           "a row is found by its label, in any case, naming its category");
    expect(rig.controller.find("").empty() && rig.controller.find("zzqq").empty(),
           "nothing typed or nothing named finds nothing");
    // A row on a page a category's row opens, named nowhere else.
    std::string pageId;
    std::string label;
    std::string category;
    for (const ui::SettingsCategory& shown : rig.controller.everyPage()) {
        for (const ui::SettingsRow& row : shown.rows) {
            const bool listed =
                std::ranges::find(rig.controller.everyPage(), row.id, &ui::SettingsCategory::id) !=
                rig.controller.everyPage().end();
            if (!label.empty() || row.kind != ui::RowKind::Page || listed) {
                continue;
            }
            for (const ui::SettingsRow& inner : rig.controller.page(row.id).rows) {
                if (label.empty() && inner.kind != ui::RowKind::Heading && !inner.id.empty() &&
                    rig.controller.find(inner.label).size() == 1) {
                    pageId = row.id;
                    label = inner.label;
                    category = shown.id;
                }
            }
        }
    }
    expect(!label.empty(), "some page holds a row of its own");
    const std::vector<app::SettingHit> deep = rig.controller.find(label);
    expect(deep.size() == 1 && deep.front().category == category &&
               deep.front().pages == std::vector<std::string>{pageId},
           "a row on a deeper page is found, with the pages leading to it");
    rig.controller.openAt(deep.front().category, deep.front().row, deep.front().pages);
    rig.frame();
    expect(rig.top() == pageId && rig.focused() == deep.front().row,
           "and opening it opens that page on the row");

    rig.controller.showCategories();
    rig.act(Button::Y);
    expect(rig.scope.has_value(), "Y in Settings opens the search on Settings");
    if (!rig.scope) {
        return;
    }
    const std::vector<app::SearchResult> lines = rig.scope->find(label);
    expect(lines.size() == 1 && lines.front().row == deep.front().row,
           "which finds its rows, deeper pages' too");
    rig.scope->open(lines.front());
    rig.frame();
    expect(rig.top() == pageId && rig.focused() == deep.front().row,
           "and a result opens Settings there");
}

/// The style kept for the default theme.
std::optional<config::InterfaceStyle> pickedStyle(const Rig& rig) {
    const auto styles = rig.onDisk().interfaceStyles;
    const auto found = styles.find("backlit");
    return found == styles.end() ? std::nullopt : std::optional{found->second};
}

void theInterfaceStyleIsPickedFromItsPictures(const fs::path& root) {
    Rig rig{root / "style"};
    const auto listed = [&rig](std::string_view id) {
        return std::ranges::any_of(rig.rows(), [id](const ui::SettingsRow& row) {
            return row.id == id;
        });
    };
    rig.controller.open();
    expect(!listed("coverBehind"), "the glass tiles cut every cover: nothing stands behind one");
    rig.focus("interfaceStyle");
    rig.act(Button::Right);
    expect(rig.focused() == "interfaceStyle" && rig.applied == 0,
           "Right looks at the next style and changes nothing");
    rig.act(Button::A);
    expect(pickedStyle(rig) == config::InterfaceStyle::Showcase && rig.applied == 1,
           "A chooses it, kept and applied");
    expect(!listed("homeLayout") && !listed("pinDock") &&
               rig.rowOf("iconSize").label == "Cover size",
           "the rows of the tiles go with it, the size staying for its covers");
    expect(rig.focused() == "interfaceStyle", "the focus stays on the styles");
    rig.act(Button::Right);
    rig.act(Button::A);
    expect(pickedStyle(rig) == config::InterfaceStyle::Wall &&
               rig.rowOf("iconSize").label == "Cover size" && !listed("homeLayout"),
           "Wall takes the icon size alone, for its covers");
    rig.controller.run("heroPages", 0);
    expect(rig.onDisk().heroPages, "a game's page can be headed by its wide picture");
    expect(!rig.onDisk().wifiPercent, "Wi-Fi shows its icon alone");
    rig.controller.run("wifiPercent", 0);
    expect(rig.onDisk().wifiPercent, "until its percentage is asked for");
    expect(rig.rowOf("coverBehind").label == "Behind covers that do not fit" &&
               rig.onDisk().coverBehind == config::CoverBehind::Plain,
           "and what stands behind covers of another shape");
    rig.act(Button::Right);
    rig.act(Button::A);
    expect(pickedStyle(rig) == config::InterfaceStyle::Split && !listed("iconSize"),
           "Split takes no size");
    const std::vector<ui::SettingsCategory> pages = rig.controller.categories();
    const auto library = std::ranges::find(pages, "Library", &ui::SettingsCategory::label);
    expect(library != pages.end() && std::ranges::find(library->rows, "listSort",
                                                       &ui::SettingsRow::id) != library->rows.end(),
           "and its list has a sort of its own on Library");
    rig.act(Button::Left);
    rig.act(Button::Left);
    rig.act(Button::Left);
    rig.act(Button::A);
    expect(pickedStyle(rig) == config::InterfaceStyle::Tiles && listed("homeLayout"), "and back");
    rig.act(Button::Left);
    expect(rig.focused() != "interfaceStyle", "Left off the first leaves the card");
}

/// The theme comes first, offers the styles it works in, and keeps the one picked for it.
void eachThemeHasItsStyles(const fs::path& root) {
    Rig rig{root / "theme-styles"};
    const auto write = [&rig](const std::string& id, const std::string& home) {
        const fs::path folder = rig.config.home / "interface-themes" / id;
        fs::create_directories(folder);
        std::ofstream{folder / "theme.json"} << R"({"format": 1, "name": ")" << id
                                             << R"(", "home": )" << home << "}";
    };
    write("one", R"({"style": "wall", "styles": ["wall"]})");
    write("two", R"({"style": "split", "styles": ["split", "showcase"]})");
    const auto show = [&rig](const std::string& id) {
        rig.interfaceThemeSettings.choose(id);
        return rig.interfaceThemeSettings.style();
    };
    rig.controller.open();
    const std::vector<ui::SettingsRow> rows = rig.controller.categories().front().rows;
    expect(rows.size() > 4 && rows[0].id == "appearance.interfacetheme" &&
               rows[1].id == "appearance.darkmode" && rows[4].id == "interfaceStyle",
           "the theme leads, its styles come after its own rows");
    using enum config::InterfaceStyle;
    expect(show("user/one") == Wall && !rig.shelf.style(), "a theme with one style has no row");
    expect(show("user/two") == Split, "a theme shows in its own style");
    const std::optional<ui::SettingsRow> styles = rig.shelf.picturedStyle();
    expect(styles && styles->choices == std::vector<std::string>{"Showcase", "Split"} &&
               styles->chosen == 1 && styles->previews &&
               styles->previews->styles == std::vector{Showcase, Split},
           "and offers the ones it works in");
    rig.shelf.run("interfaceStyle", 1);
    expect(rig.interfaceThemeSettings.style() == Showcase && show("user/one") == Wall &&
               show("backlit") == Tiles && show("user/two") == Showcase,
           "each theme comes back in the style picked for it");
    expect(rig.onDisk().interfaceStyles ==
               std::map<std::string, config::InterfaceStyle>{{"backlit", Tiles},
                                                             {"user/two", Showcase}},
           "kept on disk");
    const auto started = [&rig](const char* id, config::InterfaceStyle former) {
        settings::Settings& values = rig.preferences.values();
        values.interfaceStyles.clear();
        values.interfaceTheme = id;
        values.formerStyle = former;
        return app::InterfaceThemeSettings{rig.preferences,
                                           fs::path{OPENSU_ASSETS_DIR} / "interface-themes",
                                           rig.config.home / "interface-themes",
                                           {}}
            .style();
    };
    expect(started("", Wall) == Wall && show("user/two") == Split,
           "the one style kept before goes to the theme in use alone");
    expect(started("glass-dark", Showcase) == Showcase && show("glass") == Showcase,
           "by its id of now");
    expect(started("user/one", Tiles) == Wall, "where the theme works in it");
}

void categoriesFollowTheSavedSettings(const fs::path& root) {
    Rig rig{root / "categories"};
    rig.recorded = {library::steam::LibraryFolder{"/mnt/games/SteamLibrary", "", {{"10", 2000}}}};
    rig.controller.open();
    std::vector<std::string> names;
    for (const ui::SettingsCategory& category : rig.controller.categories()) {
        names.push_back(category.label);
    }
    const std::vector<std::string> expected{"Appearance",    "Library", "Network",
                                            "Devices",       "Display", "Audio",
                                            "Game settings", "Runners", "System"};
    expect(names == expected, "every category, Steam's page only on its tile");
    expect(rig.controller.isOpen() && rig.top() == "settings" &&
               rig.controller.category() == "Appearance" &&
               rig.focused() == "categories/appearance",
           "opens on Appearance with its tab focused");
    rig.configure(library::Source::Steam);
    const std::vector<ui::SettingsRow> rows = libraryRows(rig);
    expect(rows.size() == 2 && rows[0].label == "Steam is not running" &&
               rows[1].kind == ui::RowKind::Info && rows[1].label == "/mnt/games/SteamLibrary" &&
               rows[1].note == "1 game, 2.0 KB" && rows[1].value == "Not mounted",
           "without Steam each recorded library is a read-only row, the page says why");
    rig.controller.close();
    expect(!rig.controller.isOpen() && rig.top().empty() && rig.controller.category().empty(),
           "closed");
}

void togglesChoicesAndSliderPersist(const fs::path& root) {
    Rig rig{root / "persist"};
    rig.controller.open();
    rig.act(Button::A);
    expect(rig.focused() == "appearance.interfacetheme" && rig.applied == 0,
           "A on a tab goes into its rows and changes nothing");

    rig.focus("pinDock");
    const bool pinned = rig.preferences.values().pinLibraryDock;
    rig.act(Button::A);
    expect(rig.preferences.values().pinLibraryDock != pinned &&
               rig.onDisk().pinLibraryDock != pinned && rig.applied == 1,
           "a toggle flips, is saved and applied");

    rig.focus("iconSize");
    const int size = rig.preferences.values().iconSize;
    rig.act(Button::A);
    rig.act(Button::Right);
    rig.act(Button::Right);
    expect(rig.onDisk().iconSize == size + 2 && rig.rowOf("iconSize").level == size + 2,
           "right grows the icons, kept");
    rig.controller.setLevel("iconSize", 99);
    expect(rig.onDisk().iconSize == ui::maxIconLevel, "a click clamps to the top level");

    rig.focus("homeLayout");
    expect(rig.rowOf("homeLayout").choices ==
               std::vector<std::string>{"Scrolling", "Pages", "Dense", "List", "Covers"},
           "Home's layouts are Scrolling, Pages, Dense, List and Covers");
    rig.act(Button::A);
    rig.act(Button::Down);
    rig.act(Button::A);
    expect(rig.onDisk().homeMode.has_value(), "choosing a Home layout overrides the environment");
    const config::HomeMode first = need(rig.onDisk().homeMode, "a Home layout");
    rig.act(Button::A);
    rig.act(Button::Down);
    rig.act(Button::A);
    expect(need(rig.onDisk().homeMode, "a Home layout") != first, "and picking again changes it");

    rig.controller.openCategory("display");
    rig.frame();
    if (app::nightLightSupported()) {
        rig.focus("system.nightLight");
        const ui::SettingsRow night = rig.rowOf("system.nightLight");
        expect(night.choices.size() == 3 && night.choices[night.chosen] == "Same as desktop" &&
                   night.note == "In session mode only; the desktop has its own",
               "the night light follows the desktop, and says where it applies");
        rig.act(Button::A);
        rig.act(Button::Down);
        rig.act(Button::A);
        expect(rig.onDisk().nightLight == settings::NightLightChoice::Off &&
                   rig.rowOf("system.nightLight").choices[rig.rowOf("system.nightLight").chosen] ==
                       "Off",
               "a night light choice is kept");
    } else {
        expect(std::ranges::none_of(rig.rows(),
                                    [](const ui::SettingsRow& row) {
                                        return row.id == "system.nightLight";
                                    }),
               "without a night light to switch there is no row for it");
    }

    rig.controller.openCategory("appearance");
    rig.frame();
    rig.focus("homeLayout");
    const std::optional<config::HomeMode> mode = rig.preferences.values().homeMode;
    const ui::SettingsRow layout = rig.rowOf("homeLayout");
    rig.act(Button::A);
    expect(rig.top() == "choice" && rig.focused() == "choice/" + std::to_string(layout.chosen),
           "A on a choice lists its options, on the one chosen");
    rig.act(Button::B);
    expect(rig.top() == "settings" && rig.preferences.values().homeMode == mode,
           "Back closes the list and keeps the choice");
    rig.act(Button::A);
    const std::size_t other = (layout.chosen + 1) % layout.choices.size();
    rig.focus("choice/" + std::to_string(other));
    rig.act(Button::A);
    expect(rig.top() == "settings" && rig.rowOf("homeLayout").chosen == other &&
               rig.onDisk().homeMode != mode,
           "an option picked on the list is chosen and kept");

    rig.act(Button::B);
    expect(rig.focused() == "categories/appearance", "Back from the rows focuses the tabs");
    rig.enter("Audio");
    rig.applied = 0;
    rig.controller.setLevel("uiSounds", 43);
    expect(rig.onDisk().interfaceVolume == 45, "a volume is kept, on a step");
    expect(rig.applied > 0, "and applied at once");
    rig.controller.setLevel("uiSounds", 0);
    rig.frame();
    expect(rig.onDisk().interfaceVolume == 0 && rig.rowOf("uiSounds").note.starts_with("Off"),
           "its lowest step says it is off");

    rig.act(Button::B);
    rig.enter("Library");
    expect(rig.rowOf("installedFirst").on, "installed games come first by default");
    rig.focus("installedFirst");
    rig.act(Button::A);
    expect(!rig.onDisk().view.installedFirst, "until the player turns it off");
    rig.focus("installedOnly");
    rig.pick(1);
    expect(rig.onDisk().view.filter.where == library::Where::Here, "a filter is kept");
    rig.focus("source");
    rig.pick(1);
    expect(rig.onDisk().view.filter.source == "launcher:epic", "the source choice is kept");
    expect(rig.failures.empty(), "nothing failed to save");
}

void backAndStartLeave(const fs::path& root) {
    Rig rig{root / "back"};
    rig.controller.open();
    rig.act(Button::A);
    expect(!rig.focused().starts_with("categories/"), "A enters the rows");
    rig.act(Button::B);
    expect(rig.focused() == "categories/appearance" && rig.controller.isOpen(),
           "B leaves the rows for the tabs");
    rig.act(Button::Right);
    expect(!rig.focused().starts_with("categories/"), "Right enters them too");
    rig.controller.showCategories();
    rig.screens.frame();
    expect(rig.focused() == "categories/appearance", "the trail's Settings level goes back");
    rig.act(Button::B);
    expect(!rig.controller.isOpen(), "B on the tabs closes the screen");
    rig.controller.open();
    rig.act(Button::A);
    rig.act(Button::Start);
    expect(!rig.controller.isOpen(), "Start closes it from anywhere");
}

void theTabsGoOnPastSettings(const fs::path& root) {
    Rig rig{root / "tabs"};
    std::vector<int> out;
    const auto open = [&] {
        rig.controller.open([&out](int by) {
            out.push_back(by);
        });
        rig.screens.frame();
    };
    const auto step = [&rig](gpu2d::ui::Action action) {
        rig.screens.navigator.act(action);
        rig.screens.frame();
    };
    open();
    step(gpu2d::ui::Action::PreviousTab);
    expect(!rig.controller.isOpen() && out == std::vector{-1},
           "LB on the first category goes back out");
    open();
    const std::size_t categories = rig.controller.categories().size();
    for (std::size_t at = 1; at < categories; ++at) {
        step(gpu2d::ui::Action::NextTab);
    }
    expect(rig.controller.isOpen() && out.size() == 1 &&
               rig.controller.shownCategory() == rig.controller.categories().back().id,
           "RB goes through every category");
    step(gpu2d::ui::Action::NextTab);
    expect(!rig.controller.isOpen() && out == std::vector{-1, 1}, "and on past the last");
    rig.controller.open();
    rig.screens.frame();
    step(gpu2d::ui::Action::PreviousTab);
    expect(rig.controller.isOpen(), "opened from elsewhere, the categories end there");
    rig.controller.close();
}

/// Types `folder` into the chooser's path field and submits it.
void choose(Rig& rig, const fs::path& folder) {
    expect(rig.paths.active(), "the chooser is up");
    rig.focus(app::FolderChooserScreen::fieldId);
    rig.typeAndSubmit(folder.string());
}

void installFoldersPersistPerStore(const fs::path& root) {
    Rig rig{root / "installs"};
    const fs::path library = rig.config.home / "games";
    const fs::path epic = root / "installs" / "epic";
    fs::create_directories(library);
    fs::create_directories(epic);
    rig.controller.open();
    rig.enter("Install folders");
    expect(rig.rowOf("install.default").value == "Not set: each store's own",
           "no default at first");
    expect(rig.rowOf("install.Epic").value == (rig.config.home / "Games").string() &&
               rig.rowOf("install.Epic").note == "Epic's own default",
           "Epic shows legendary's own default folder, marked as the store's");
    expect(rig.rowOf("install.GOG").value == (rig.config.dataDir / "gog-games").string(),
           "GOG shows where gogdl installs under " OPENSU_DISPLAY_NAME "'s data");
    expect(rig.rowOf("install.Steam").value.starts_with("Steam's default library"),
           "Steam's default is named as unknown while Steam is not running");

    rig.focus("install.default");
    rig.act(Button::A);
    expect(rig.paths.active() && rig.focused() == app::FolderChooserScreen::useId,
           "A on a folder row opens the chooser on Use this folder");
    const gpu2d::ui::TextField* path = rig.field(app::FolderChooserScreen::fieldId);
    expect(path != nullptr && path->text() == rig.config.home.string(),
           "the path field shows the folder shown");
    rig.focus("folders/dir/games");
    rig.act(Button::A);
    expect(rig.focused() == app::FolderChooserScreen::useId &&
               rig.field(app::FolderChooserScreen::fieldId)->text() == library.string(),
           "A on a folder goes into it, back on Use this folder");
    rig.act(Button::Left);
    expect(rig.field(app::FolderChooserScreen::fieldId)->text() == rig.config.home.string(),
           "Left goes up a level");
    rig.focus("folders/dir/games");
    rig.act(Button::A);
    rig.act(Button::A);
    expect(!rig.paths.active() && rig.onDisk().installFolders.defaultFolder() == library,
           "Use this folder takes it and the default is kept");
    expect(rig.onDisk().installFolders.effective(library::Source::Gog) == library,
           "a store follows it");
    expect(rig.rowOf("install.Epic").value == library.string() &&
               rig.rowOf("install.Epic").note == "From the default install folder",
           "the row shows the folder and that it is the default");

    rig.focus("install.Epic");
    rig.act(Button::A);
    choose(rig, epic);
    expect(rig.onDisk().installFolders.effective(library::Source::Epic) == epic &&
               rig.onDisk().installFolders.effective(library::Source::Steam) == library,
           "an override beats the default for its own store only");

    rig.focus("install.Epic");
    rig.act(Button::A);
    rig.focus("folders/drop");
    rig.act(Button::A);
    expect(rig.onDisk().installFolders.effective(library::Source::Epic) == library,
           "the clear entry makes the store follow the default again");
    expect(!rig.paths.active() && rig.failures.empty(), "no failure");
}

void refusedFoldersStayOpen(const fs::path& root) {
    Rig rig{root / "refused"};
    const fs::path readonly = root / "refused" / "readonly";
    fs::create_directories(readonly);
    fs::permissions(readonly, fs::perms::owner_read | fs::perms::owner_exec);
    rig.controller.open();
    rig.enter("Install folders");
    rig.focus("install.default");
    rig.act(Button::A);

    choose(rig, readonly);
    const bool root0 = ::geteuid() == 0;
    expect(root0 || (rig.paths.active() && !rig.paths.refusal().empty() &&
                     rig.onDisk().installFolders.defaultFolder().empty()),
           "a folder that cannot be written is refused on the card and nothing is kept");
    rig.act(Button::B);
    expect(!rig.paths.active(), "B cancels the chooser");
    expect(rig.onDisk().installFolders.defaultFolder().empty(), "cancelling keeps nothing");
    fs::permissions(readonly, fs::perms::owner_all);
}

void typedPathIsValidated(const fs::path& root) {
    Rig rig{root / "typed"};
    const fs::path good = root / "typed" / "typed-games";
    fs::create_directories(good);
    rig.controller.open();
    rig.enter("Install folders");
    rig.focus("install.GOG");
    rig.act(Button::A);
    rig.focus(app::FolderChooserScreen::fieldId);
    rig.act(Button::A);
    expect(rig.pad.isOpen() && rig.screens.navigator.typing(),
           "A on the path field brings up the keyboard");
    rig.pad.act(Button::B);
    rig.frame();
    expect(!rig.pad.isOpen() && rig.paths.active(), "B on the keyboard closes it, not the chooser");
    rig.typeAndSubmit((root / "typed" / "absent").string());
    expect(rig.paths.active() && rig.paths.refusal() == "that folder does not exist",
           "a missing typed path is refused on the card and stays up");
    rig.typeAndSubmit(good.string());
    expect(!rig.paths.active() &&
               rig.onDisk().installFolders.storeFolder(library::Source::Gog) == good,
           "a good typed path is taken");
}

/// A tree that notes which grants it gave back.
class ReleasingTree final : public library::roms::RomTree {
  public:
    explicit ReleasingTree(std::vector<fs::path>& released) : released_{released} {
    }

    [[nodiscard]] std::optional<std::vector<library::roms::RomNode>>
    children(const fs::path& /*folder*/) const override {
        return std::nullopt;
    }
    [[nodiscard]] std::unique_ptr<library::roms::RomFile>
    open(const fs::path& /*file*/) const override {
        return nullptr;
    }
    [[nodiscard]] std::string label(const fs::path& folder) const override {
        return folder.filename().string();
    }
    [[nodiscard]] std::string writeRefusal(const fs::path& /*folder*/) const override {
        return {};
    }
    void release(const fs::path& folder) const override {
        released_.push_back(folder);
    }
    [[nodiscard]] bool place(const fs::path& /*folder*/, std::string_view /*relative*/,
                             const fs::path& /*staged*/, std::string& /*error*/) const override {
        return false;
    }

  private:
    std::vector<fs::path>& released_;
};

void oneRomFolderIsRemoved(const fs::path& root) {
    Rig rig{root / "remove"};
    const fs::path kept = root / "remove" / "kept";
    const fs::path gone = root / "remove" / "gone";
    fs::create_directories(kept);
    rig.preferences.values().romFolders = {kept, gone};
    rig.controller.refresh();
    rig.controller.open();
    rig.enter("Library");
    const std::string row = "roms.remove." + gone.string();
    expect(rig.rowOf(row).value == "Remove", "each added folder has a Remove row");
    rig.focus(row);
    rig.act(Button::A);
    expect(rig.top() == "dialog" && rig.preferences.values().romFolders.size() == 2,
           "Remove asks first");
    rig.act(Button::B);
    expect(rig.top() == "settings" && rig.preferences.values().romFolders.size() == 2,
           "Back on the question keeps the folder");
    rig.focus(row);
    rig.act(Button::A);
    rig.focus("dialog/1");
    rig.act(Button::A);
    expect(rig.onDisk().romFolders == std::vector<fs::path>{kept} && rig.romFolderChanges == 1 &&
               rig.onDisk().findRomFolders && fs::is_directory(kept),
           "a folder not on disk is forgotten, kept, and read at once; the other stays");
    expect(rig.said.back().text == "ROM folder removed", "the removal is told");

    rig.focus("roms.remove." + kept.string());
    rig.act(Button::A);
    rig.focus("dialog/1");
    rig.act(Button::A);
    expect(rig.onDisk().romFolders.empty() && !rig.onDisk().findRomFolders &&
               rig.rowOf("roms.list").value == "None" && fs::is_directory(kept),
           "the last folder gone, none is looked for and its files stay");
    rig.focus("roms.reset");
    rig.act(Button::A);
    expect(rig.onDisk().findRomFolders && rig.rowOf("roms.list").value == "Found automatically",
           "finding them again turns the search back on");
}

void oneGameFolderIsRemoved(const fs::path& root) {
    Rig rig{root / "remove-game-folder"};
    const fs::path kept = root / "remove-game-folder" / "kept";
    const fs::path wrong = root / "remove-game-folder" / "wrong";
    fs::create_directories(wrong);
    rig.preferences.values().gameFolders = {kept, wrong};
    rig.controller.refresh();
    rig.controller.open();
    rig.enter("Library");
    const std::string row = "games.remove." + wrong.string();
    expect(rig.rowOf(row).value == "Remove", "each game folder has a Remove row");
    rig.focus(row);
    rig.act(Button::A);
    expect(rig.top() == "dialog" && rig.preferences.values().gameFolders.size() == 2,
           "removing a game folder asks first");
    rig.focus("dialog/1");
    rig.act(Button::A);
    expect(rig.onDisk().gameFolders == std::vector<fs::path>{kept} && rig.romFolderChanges == 1 &&
               fs::is_directory(wrong),
           "that folder is forgotten and kept on disk; the other stays, and the library is read");
    expect(rig.said.back().text == "Game folder removed", "the game folder's removal is told");
}

void aRemovedFolderGivesItsGrantBack(const fs::path& root) {
    Rig rig{root / "grants"};
    const fs::path shared{"content://tree/shared"};
    const fs::path alone{"content://tree/alone"};
    const fs::path other{"content://tree/other"};
    settings::Settings& v = rig.preferences.values();
    v.romFolders = {shared, alone, other};
    v.gameFolders = {shared};
    std::vector<fs::path> released;
    app::RomFolderSettings folders{rig.preferences,
                                   rig.config,
                                   rig.screens.navigator,
                                   rig.sounds,
                                   std::make_unique<ReleasingTree>(released),
                                   {.changed =
                                        [] {
                                        },
                                    .say =
                                        [](const std::string&) {
                                        }}};
    const auto remove = [&](const fs::path& folder) {
        folders.run("roms.remove." + folder.string(), 0);
        rig.screens.frame();
        rig.focus("dialog/1");
        rig.act(Button::A);
    };
    remove(alone);
    expect(released == std::vector<fs::path>{alone}, "a folder nothing else names is released");
    remove(shared);
    expect(released.size() == 1, "a folder a setting still names keeps its grant");
    v.gameFolders.clear();
    folders.run("roms.reset", 0);
    expect(released == std::vector<fs::path>{alone, other},
           "finding them automatically releases what it forgets");
}

void theFirstRomFolderKeepsThoseFound() {
    config::Config found;
    found.romRoots = {"/found/a", "/found/b"};
    settings::Settings kept;
    app::keepRomFolder(kept, found, "/picked");
    expect(kept.romFolders == std::vector<fs::path>{"/found/a", "/found/b", "/picked"},
           "the folders in use stay beside the first one picked");
    app::keepRomFolder(kept, found, "/picked/too");
    expect(kept.romFolders.size() == 4, "a list the player has only grows by the one picked");
    settings::Settings none;
    none.findRomFolders = false;
    app::keepRomFolder(none, found, "/picked");
    expect(none.romFolders == std::vector<fs::path>{"/picked"},
           "nothing found comes back once the player took every folder off");
}

void rootsAreAddedAndReset(const fs::path& root) {
    Rig rig{root / "roots"};
    const fs::path roms = root / "roots" / "roms";
    fs::create_directories(roms);
    rig.controller.open();
    rig.enter("Library");
    rig.focus("roms.add");
    rig.act(Button::A);
    choose(rig, roms);
    expect(rig.onDisk().romFolders == std::vector<fs::path>{roms} && rig.romFolderChanges == 1,
           "a ROM folder is kept and read at once");
    rig.focus("roms.add");
    rig.act(Button::A);
    choose(rig, roms);
    expect(rig.onDisk().romFolders.size() == 1, "the same folder is not added twice");
    rig.focus("roms.reset");
    rig.act(Button::A);
    expect(rig.onDisk().romFolders.empty() && rig.romFolderChanges == 3,
           "reset goes back to automatic, read at once");

    rig.focus("steam.add");
    rig.act(Button::A);
    choose(rig, roms);
    expect(rig.onDisk().steamRoots.empty() &&
               rig.paths.refusal() == "that folder holds no Steam installation",
           "a folder with no Steam installation is refused");
}

void hiddenAndEmulatorsReset(const fs::path& root) {
    Rig rig{root / "reset"};
    library::Game game;
    game.id = "steam:1";
    game.title = "Hades";
    rig.preferences.values().hidden.set(game, true);
    rig.preferences.save();
    rig.controller.open();
    rig.enter("Library");
    expect(rig.rowOf("hidden").value == "1 game", "the hidden count is shown");
    rig.focus("hidden");
    rig.act(Button::A);
    expect(rig.onDisk().hidden.keys().empty() && rig.rowOf("hidden").value == "None hidden",
           "show hidden games again clears them");
}

void theKeyboardsSizeIsASliderOnControllers(const fs::path& root) {
    Rig rig{root / "keyboard"};
    rig.controller.open();
    rig.enter("Buttons and shortcuts");
    expect(rig.rowOf("keyboardSize").kind == ui::RowKind::Slider &&
               rig.rowOf("keyboardSize").level == input::defaultKeyboardSize,
           "Controllers has the on-screen keyboard's size beside its style");
    rig.controller.setLevel("keyboardSize", 148);
    expect(rig.onDisk().keyboard.size == 150 && rig.rowOf("keyboardSize").level == 150 &&
               rig.applied == 1,
           "a click lands on the nearest step, kept and applied");

    rig.controller.setLevel("keyboardSeeThrough", 43);
    rig.controller.run("keyboardLanguage", -1);
    expect(rig.onDisk().keyboard.seeThrough == 40 &&
               rig.onDisk().keyboard.language == input::KeyboardLanguage::Turkish &&
               rig.rowOf("keyboardLanguage").value == "Türkçe" && rig.applied == 3,
           "beside its language and how see-through it is");

    std::string error;
    expect(settings::writeKeyboardChoice(
               rig.file, {.style = input::KeyboardStyle::Regular, .size = 200}, error),
           "opensu-input-method keeps another");
    rig.controller.openCategory("buttons");
    rig.frame();
    expect(rig.rowOf("keyboardSize").level == 200 && rig.rowOf("keyboard").value == "Regular" &&
               rig.applied == 4,
           "which Settings shows and applies when it opens");
}

void shortcutsAreListedAddedAndRemoved(const fs::path& root) {
    Rig rig{root / "controls"};
    rig.controller.open();
    rig.enter("Buttons and shortcuts");
    expect(std::ranges::none_of(rig.rows(),
                                [](const ui::SettingsRow& row) {
                                    return row.id.starts_with("keys.");
                                }) &&
               rig.rowOf("shortcuts").kind == ui::RowKind::Page,
           "Controllers lists Shortcuts as a page, not its rows");
    rig.focus("shortcuts");
    rig.act(Button::A);
    expect(rig.top() == "shortcuts" &&
               rig.controller.category() == "Devices › Buttons and shortcuts › Shortcuts",
           "A opens the shortcuts");
    expect(rig.rowOf("keys.y").value == "Y" && rig.rowOf("keys.y").kind == ui::RowKind::Page,
           "an action's row reads its key and opens its page");
    expect(rig.rowOf("keys.confirm").value == "Enter, Space", "every key of an action is listed");
    expect(rig.rowOf("keys.volumeUp").value == "Ctrl+Up, VolumeUp" &&
               rig.rowOf("keys.volumeUp").note == "Over a game too" &&
               rig.rowOf("keys.closeGame").value == "None",
           "the actions that also work over a game are listed with their keys, marked so");

    rig.focus("keys.y");
    rig.act(Button::A);
    expect(rig.top() == "keys.y" &&
               rig.controller.category() ==
                   "Devices › Buttons and shortcuts › Shortcuts › Search on Home",
           "A opens the action's keys");
    expect(rig.rowOf("keys.y.remove.0").label == "Y", "each key is a row");
    rig.focus("keys.y.add");
    rig.act(Button::A);
    expect(rig.shortcutEditor.capturing() && rig.rowOf("keys.y.add").value == "Press the new key",
           "Add a key listens and the row says so");
    rig.act(Button::A);
    expect(rig.shortcutEditor.capturing(), "buttons do nothing on the screen meanwhile");

    rig.shortcutEditor.captureKey(need(input::comboNamed("e"), "a key name"));
    expect(rig.shortcutEditor.capturing() && rig.said.back().error &&
               rig.said.back().text.find("already Menu") != std::string::npos,
           "a key another action has is refused and the editor keeps listening");
    rig.shortcutEditor.captureKey(need(input::comboNamed("shift+f9"), "a key name"));
    const std::vector<input::Combo> both{need(input::comboNamed("y"), "a key name"),
                                         need(input::comboNamed("shift+f9"), "a key name")};
    expect(!rig.shortcutEditor.capturing() && rig.shortcuts.keysOf(input::Action::Y) == both,
           "a free combination is added beside the key it had");
    expect(rig.onDisk().shortcuts.keys.at(input::Action::Y) == both,
           "and kept through the preferences");
    expect(rig.rowOf("keys.y.remove.1").label == "Shift+F9" &&
               rig.rowOf("keys.y.remove.0").note == "The one prompts show",
           "the page lists both, the first named as the one prompts show");

    const auto event = [](Button button, bool pressed) {
        gamepad::Event made;
        made.button = button;
        made.pressed = pressed;
        return made;
    };
    rig.focus("keys.y.add");
    rig.act(Button::A);
    rig.shortcutEditor.capturePad({event(Button::Guide, true), event(Button::Up, true)});
    expect(rig.shortcutEditor.capturing() && rig.onDisk().shortcuts.pads.empty(),
           "Shortcuts takes no Guide chord");
    rig.shortcutEditor.capturePad({event(Button::Up, false), event(Button::Guide, false),
                                   event(Button::B, true), event(Button::B, false)});
    expect(!rig.shortcutEditor.capturing(), "B cancels");

    rig.focus("keys.y.remove.0");
    rig.act(Button::A);
    expect(rig.top() == "dialog" && rig.shortcuts.keysOf(input::Action::Y) == both,
           "removing asks first");
    rig.focus("dialog/1");
    rig.act(Button::A);
    expect(rig.shortcuts.primary(input::Action::Y) == input::comboNamed("shift+f9") &&
               rig.shortcuts.keysOf(input::Action::Y).size() == 1,
           "Remove takes the key away; the other becomes the one prompts show");
    rig.focus("keys.y.remove.0");
    rig.act(Button::A);
    rig.focus("dialog/1");
    rig.act(Button::A);
    expect(rig.shortcuts.keysOf(input::Action::Y).empty() &&
               rig.onDisk().shortcuts.keys.at(input::Action::Y).empty() &&
               std::ranges::any_of(rig.rows(),
                                   [](const ui::SettingsRow& row) {
                                       return row.label == "No keys";
                                   }),
           "an action can be left with no key, and is kept so");
    rig.focus("keys.y.reset");
    rig.act(Button::A);
    expect(rig.shortcuts.keysOf(input::Action::Y) ==
                   std::vector<input::Combo>{need(input::comboNamed("y"), "a key name")} &&
               rig.onDisk().shortcuts.keys.empty(),
           "Restore its keys puts back the shipped one");

    rig.focus("keys.y.remove.0");
    rig.act(Button::A);
    rig.focus("dialog/1");
    rig.act(Button::A);
    rig.act(Button::B);
    expect(rig.top() == "shortcuts" && rig.rowOf("keys.y").value == "None",
           "Back returns to the list, which follows");
    rig.focus("shortcuts.reset");
    rig.act(Button::A);
    expect(rig.top() == "dialog" && rig.focused() == "dialog/1" &&
               rig.shortcuts.keysOf(input::Action::Y).empty(),
           "restoring asks first, Restore focused, and nothing is restored yet");
    rig.act(Button::B);
    expect(rig.top() == "shortcuts" && rig.focused() == "shortcuts.reset",
           "Back cancels the question");
    rig.act(Button::A);
    rig.focus("dialog/1");
    rig.act(Button::A);
    expect(rig.top() == "shortcuts" && rig.onDisk().shortcuts == input::ShortcutOverrides{} &&
               rig.rowOf("keys.y").value == "Y",
           "restore puts every key back");
}

void mappingsAreReachedFromControllers(const fs::path& root) {
    Rig rig{root / "mappings"};
    rig.controller.open();
    rig.enter("Buttons and shortcuts");
    const std::vector<ui::SettingsRow> rows = rig.rows();
    const auto global = std::ranges::find(rows, "mapping.global", &ui::SettingsRow::id);
    const auto at = static_cast<std::size_t>(global - rows.begin());
    expect(at > 0 && at + 2 < rows.size() && rows[at - 1].kind == ui::RowKind::Heading &&
               rows[at + 1].id == "mapping.emulators" && rows[at + 1].kind == ui::RowKind::Page &&
               rows[at + 2].id == "mapping.steamInput",
           "the buttons start with the mappings and the Steam Input switch");
    expect(std::ranges::none_of(rows,
                                [](const ui::SettingsRow& row) {
                                    return row.id.starts_with("chord.");
                                }) &&
               rig.rowOf("mapping.guideChords").kind == ui::RowKind::Action,
           "Guide chords is a row of Controllers, beside Shortcuts, that opens the mapping card");
    rig.focus("mapping.emulators");
    rig.act(Button::A);
    expect(rig.top() == "mapping.emulators" &&
               rig.controller.category() == "Devices › Buttons and shortcuts › Emulator mappings",
           "A opens the page of emulators' mappings");
    expect(rig.rows().size() == 2 && rig.rowOf("mapping.emulator.mgba").label == "mGBA",
           "one row per emulator");
    rig.focus("mapping.emulator.mgba");
    rig.act(Button::A);
    expect(rig.mappings.active() && rig.mappingPage.title() == "Controls · mGBA",
           "A opens that emulator's mapping");
    rig.mappings.close();
    rig.act(Button::B);
    expect(rig.top() == "buttons" && rig.controller.category() == "Devices › Buttons and shortcuts",
           "Back returns to Controls");
    rig.focus("mapping.steamInput");
    rig.act(Button::A);
    expect(rig.rowOf("mapping.steamInput").on &&
               settings::MappingStore{rig.config.configDir / settings::mappingsFile}
                   .load()
                   .steamInputGlobal(),
           "A turns Steam Input on for every game and keeps it");
    rig.focus("mapping.global");
    rig.act(Button::A);
    expect(rig.mappings.active() && rig.mappingPage.title() == "Button mapping",
           "A opens the global mapping");
}

void guideChordsOpenOnTheMappingCard(const fs::path& root) {
    Rig rig{root / "chords"};
    rig.controller.open();
    rig.enter("Buttons and shortcuts");
    expect(rig.rowOf("mapping.guideChords").label == "Global chords" &&
               rig.rowOf("mapping.guideChords").value ==
                   std::to_string(rig.shortcuts.chords().size()),
           "Controls' Global chords row counts the chords");
    rig.focus("mapping.guideChords");
    rig.act(Button::A);
    expect(rig.mappings.active() && rig.mappingPage.title() == "Global chords" &&
               rig.mappingPage.focusName() == "button.a",
           "A opens them on the mapping card, as Button mapping opens a mapping");
    rig.mappings.runItem("button.b");
    rig.mappings.act(Button::Down);
    rig.mappings.act(Button::A);
    expect(rig.mappingPage.state() == "board" && rig.chordChanges == 1 &&
               rig.onDisk().shortcuts.pads != input::ShortcutOverrides{}.pads,
           "a chord picked there is kept through the preferences and the pads are told");
    rig.mappings.close();
    expect(rig.rowOf("mapping.guideChords").value == std::to_string(rig.shortcuts.chords().size()),
           "and the row follows");
}

void theGuideButtonsActionsAreSetOnControllers(const fs::path& root) {
    Rig rig{root / "gestures"};
    rig.controller.open();
    rig.enter("Buttons and shortcuts");
    expect(rig.rowOf("gesture.doubleTapGuide").value == "Swap screens" &&
               rig.rowOf("gesture.holdGuide").value == "Nothing",
           "Guide's double press and hold are rows of Controllers");
    expect(std::ranges::none_of(rig.rows(),
                                [](const ui::SettingsRow& row) {
                                    return row.id == "gesture.holdQuickMenu";
                                }),
           "with no quick settings button, only Guide's");
    rig.controller.run("gesture.doubleTapGuide", -1);
    expect(rig.onDisk().shortcuts.gestures.size() == 1 && rig.chordChanges == 1 &&
               rig.rowOf("gesture.doubleTapGuide").value != "Swap screens",
           "another action is kept in the settings file and the pads are told");
}

bool hasCall(const test::FakeSteam& steam, const std::string& part) {
    for (const std::string& call : steam.calls()) {
        if (call.find(part) != std::string::npos) {
            return true;
        }
    }
    return false;
}

/// Hands the loop the Steam worker's answers until `done` holds.
template <class Done> void settle(Rig& rig, Done done, const char* what = "Steam answers") {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{10};
    while (!done() && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
        rig.controller.service();
    }
    expect(done(), what);
}

void steamLibrariesWhileSteamRuns(const fs::path& root) {
    using nlohmann::json;
    std::mutex mutex;
    int defaultIndex = 1;
    test::FakeSteam steam{[&](const std::string& expression) -> json {
        const std::lock_guard lock{mutex};
        if (expression.find("SetDefaultInstallFolder(") != std::string::npos) {
            defaultIndex = expression[expression.find('(') + 1] - '0';
        }
        if (expression.find("GetInstallFolders") == std::string::npos) {
            return json{};
        }
        return json::array({{{"nFolderIndex", 0},
                             {"strFolderPath", "/home/p/.local/share/Steam"},
                             {"nFreeSpace", "2000"},
                             {"nCapacity", "4000"},
                             {"bIsDefaultFolder", defaultIndex == 0},
                             {"vecApps", json::array({{{"nAppID", 220}, {"nAppSize", "1000"}}})}},
                            {{"nFolderIndex", 1},
                             {"strFolderPath", "/mnt/empty"},
                             {"bIsDefaultFolder", defaultIndex == 1},
                             {"vecApps", json::array()}},
                            {{"nFolderIndex", 2},
                             {"strFolderPath", "/mnt/games"},
                             {"bIsDefaultFolder", defaultIndex == 2},
                             {"vecApps", json::array({{{"nAppID", 1}, {"nAppSize", 10}}})}}});
    }};
    Rig rig{root, true, steam.port()};
    rig.steamReady = true;
    rig.controller.open();
    rig.configure(library::Source::Steam);
    settle(rig, [&rig] {
        return libraryRows(rig).size() == 4;
    });
    expect(rig.rowOf("steamLibraries.library.0").note == "1 game, 1.0 KB · 2.0 KB free of 4.0 KB" &&
               rig.rowOf("steamLibraries.library.1").value == "Default" &&
               rig.rowOf("steamLibraries.library.2").value == "Make default",
           "each library shows its games, size, free space and whether it is the default");
    rig.focus("steamLibraries.library.2");
    rig.act(Button::A);
    settle(rig, [&rig] {
        return rig.rowOf("steamLibraries.library.2").value == "Default";
    });
    expect(hasCall(steam, "SetDefaultInstallFolder(2)"), "A makes a library the default");
    rig.controller.close();
    rig.controller.openCategory("installs");
    rig.act(Button::Right);
    expect(rig.rowOf("install.Steam").value == "/mnt/games" &&
               rig.rowOf("install.Steam").note.starts_with("Steam's own default"),
           "the Install folders page shows Steam's default library as Steam's own");
    rig.controller.close();
    rig.controller.open();
    rig.configure(library::Source::Steam);
    settle(rig, [&rig] {
        return libraryRows(rig).size() == 4;
    });

    expect(rig.rowOf("steamLibraries.library.0").secondary.empty(),
           "Steam's own library is not removed");
    rig.focus("steamLibraries.library.2");
    rig.act(Button::X);
    expect(!rig.said.empty() && rig.said.back().error &&
               rig.said.back().text.find("uninstall or move them") != std::string::npos &&
               !hasCall(steam, "RemoveInstallFolder"),
           "removing a library with games is refused with the reason");
    rig.focus("steamLibraries.library.1");
    rig.act(Button::X);
    expect(rig.top() == "dialog" && rig.focused() == "dialog/1" &&
               !hasCall(steam, "RemoveInstallFolder"),
           "removing an empty library asks first, Remove focused");
    rig.focus("dialog/1");
    rig.act(Button::A);
    settle(
        rig,
        [&steam] {
            return hasCall(steam, "RemoveInstallFolder(1)");
        },
        "Remove on the question removes the empty library");

    const fs::path added = root / "new-library";
    fs::create_directories(added);
    rig.focus("steamLibraries.add");
    rig.act(Button::A);
    choose(rig, added);
    settle(
        rig,
        [&steam, &added] {
            return hasCall(steam, "AddInstallFolder(\"" + added.string() + "\")");
        },
        "a chosen folder is added as a library");
}

/// Every file under `dir` with its size, to show a folder was only read.
std::vector<std::string> treeOf(const fs::path& dir) {
    std::vector<std::string> tree;
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator{dir}) {
        tree.push_back(entry.path().string() +
                       (entry.is_regular_file() ? " " + std::to_string(entry.file_size()) : ""));
    }
    std::ranges::sort(tree);
    return tree;
}

void wineRunnerIsPicked(const fs::path& root) {
    Rig rig{root};
    const auto binary = [](const fs::path& path) {
        fs::create_directories(path.parent_path());
        std::ofstream{path} << "#!/bin/sh\n";
        fs::permissions(path, fs::perms::owner_all);
        return path;
    };
    const fs::path system = binary(root / "bin" / "wine");
    const fs::path steamRoot = root / "steam";
    fs::create_directories(steamRoot / "config");
    const fs::path ge = binary(steamRoot / "compatibilitytools.d/GE-Proton9-20/files/bin/wine");
    const fs::path proton = binary(steamRoot / "steamapps/common/Proton 9.0/files/bin/wine");
    rig.config.executablePath = {root / "bin"};
    rig.config.steamRoots = {steamRoot};
    const std::vector<std::string> steamBefore = treeOf(steamRoot);

    rig.controller.open();
    rig.enter("Wine");
    expect(rig.rowOf("wine.runner").value == "Automatic (GE-Proton 9-20)",
           "Automatic is the default and names what it resolves to now: Steam's newest Proton");
    expect(rig.rowOf("wine.prefix").value == (root / "data" / "wine-prefix").string(),
           "one shared prefix under the data folder");
    expect(rig.rowOf("wine.own").value == "None" &&
               rig.rowOf("wine.steam").value == "Left to Steam",
           "no game has its own prefix and Steam is left alone");
    rig.focus("wine.runner");
    std::vector<fs::path> picked;
    for (int press = 0; press < 4; ++press) {
        rig.pick(1);
        picked.push_back(rig.onDisk().wineRunner);
    }
    expect(picked == std::vector<fs::path>{ge, proton, system, {}},
           "Right steps through every runner found and back to Automatic, each kept");
    rig.pick(-1);
    expect(rig.onDisk().wineRunner == system && rig.rowOf("wine.runner").value == "System Wine",
           "Left steps back, wrapping");
    expect(rig.rowOf("wine.runtime:" + ge.string()).value == "Not used",
           "a runner no game uses says so");
    rig.focus("wine.keep");
    rig.act(Button::A);
    expect(!rig.onDisk().keepGeProtonCurrent &&
               rig.rowOf("wine.check").note == "Downloads only when pressed",
           "keeping GE-Proton up to date turns off, kept, and Check now says it is the only way");
    rig.act(Button::A);
    expect(rig.onDisk().keepGeProtonCurrent, "and back on");
    expect(treeOf(steamRoot) == steamBefore, "Steam's folders are only read");

    library::Game game;
    game.id = "gog:2";
    game.source = library::Source::Gog;
    game.sourceId = "2";
    game.windowsInstall = true;
    game.launch = library::LaunchSpec{.program = "gogdl", .args = {"launch"}};
    expect(rig.wine.prepare(game).refusal.empty() &&
               game.launch.args ==
                   std::vector<std::string>{"launch", "--wine", system.string(), "--wine-prefix",
                                            (root / "data" / "wine-prefix").string()},
           "a launch gets the runner picked here and the shared prefix");
}

void writeFile(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text;
}

/// A plugin the player added runs only after its permissions are accepted in the dialog, and a
/// changed set of permissions asks again.
void pluginsAskBeforeTheyRun(const fs::path& root) {
    const fs::path dir = root / "data" / "plugins" / "probe";
    const std::string manifest = R"({"id": "probe", "name": "Probe", "version": "0.1", "api": 1,
        "permissions": {"read": {"data": ["{xdg_data}/probe"]}}})";
    writeFile(dir / "plugin.json", manifest);
    writeFile(dir / "main.lua", "opensu.register_playtime_source{claims = {source = 'rom', "
                                "systems = {'switch'}}, read = function() return {} end}");
    {
        Rig rig{root};
        rig.controller.open();
        rig.enter("Plugins");
        const ui::SettingsRow& row = rig.rowOf("plugins.probe");
        expect(row.kind == ui::RowKind::Toggle && !row.on && row.note.starts_with("Added by you"),
               "a plugin the player added starts off");
        expect(rig.rowOf("plugins.probe.access").value ==
                   "Reads " + (root / "xdg-data" / "probe").string(),
               "its row says what it can read");
        rig.focus("plugins.probe");
        rig.act(Button::A);
        const auto* question = dynamic_cast<const gpu2d::ui::Dialog*>(rig.screens.navigator.top());
        expect(question != nullptr && question->title() == "Turn on Probe?" &&
                   rig.focused() == "dialog/1",
               "turning it on asks first, on Turn on");
        const std::string& body = question->body();
        expect(body.find("It can read what is in " + (root / "xdg-data" / "probe").string() +
                         ".") != std::string::npos &&
                   body.find("It does not use the network.") != std::string::npos,
               "the question lists every permission in words");
        expect(!rig.onDisk().plugins.contains("probe"), "nothing is kept before the answer");
        rig.act(Button::B);
        expect(rig.top() != "dialog" && !rig.rowOf("plugins.probe").on, "Back leaves it off");
        rig.focus("plugins.probe");
        rig.act(Button::A);
        rig.act(Button::A);
        expect(rig.top() != "dialog" && rig.rowOf("plugins.probe").on, "Turn on turns it on");
        const settings::PluginChoice kept = rig.onDisk().plugins.at("probe");
        expect(kept.enabled && kept.granted == std::vector<std::string>{"read:{xdg_data}/probe"},
               "the exact permissions accepted are kept");
    }
    writeFile(dir / "plugin.json",
              R"({"id": "probe", "name": "Probe", "version": "0.2", "api": 1,
        "permissions": {"read": {"data": ["{xdg_data}/probe", "{home}"]}}})");
    Rig rig{root};
    rig.controller.open();
    rig.enter("Plugins");
    expect(!rig.rowOf("plugins.probe").on &&
               rig.rowOf("plugins.probe").note.ends_with("asks you to accept what it can use"),
           "a plugin whose permissions grew is off until they are accepted again");
}

/// What is saved outside Settings' own rows reaches them, and so does what the entry cards and the
/// Wii Remotes' fitting do.
void theRowsFollowWhatIsSaved(const fs::path& root) {
    Rig rig{root / "follows-saved"};
    rig.controller.openCategory("audio");
    rig.frame();
    expect(rig.rowOf("uiSounds").level == 100, "the interface sounds play in full");
    rig.preferences.values().interfaceVolume = 30;
    rig.preferences.save();
    expect(rig.rowOf("uiSounds").level == 30, "a change saved elsewhere shows");

    rig.controller.openCategory("buttons");
    rig.frame();
    expect(rig.rowOf("wii.pointer").value == "Not fitted", "no pointer fitted");
    rig.wiiRemotes.run("wii.pointer", 0);
    expect(rig.rowOf("wii.pointer").value == "Top-left corner", "the corner asked for shows");
    rig.wiiRemotes.run("wii.pointer", 0);
    expect(rig.rowOf("wii.pointer").value == "Not fitted", "and goes when it stops");

    rig.preferences.values().saveShare = settings::SaveShareKind::Folder;
    rig.preferences.save();
    rig.controller.openCategory("profiles");
    rig.frame();
    expect(rig.rowOf("saves.passphrase").value == "Set", "no passphrase yet");
    rig.saveSettings.run("saves.passphrase", 0);
    rig.frame();
    rig.typeAndSubmit("correct horse");
    expect(rig.rowOf("saves.passphrase").value == "Change", "the one typed is kept");
}

/// Game settings, mappings, the mouse mode, integrations and profiles change on other screens too,
/// and by themselves; Settings' rows follow each.
void theRowsFollowTheirOwners(const fs::path& root) {
    Rig rig{root / "follows-owners"};
    const auto redrawn = [&rig](const std::string& what, const auto& change) {
        static_cast<void>(rig.controller.categories());
        const std::uint64_t before = rig.controller.revision();
        change();
        expect(rig.controller.revision() != before, (what + " has the page drawn again").c_str());
    };
    redrawn("a game setting", [&rig] {
        rig.gameSettings.layers().set(settings::Layer{settings::Layer::Kind::Global, ""},
                                      library::emulatorKey, "snes9x");
        rig.gameSettings.save();
    });
    redrawn("a mapping", [&rig] {
        rig.mappings.runSetting("mapping.steamInput", 0);
    });
    redrawn("an integration", [&rig] {
        rig.inForce.choose(settings::IntegrationChoices{});
    });

    redrawn("a host's answer about its ROMs", [&rig] {
        rig.lanRoms.opening(app::LanRoms::pageOf("den"));
    });
    redrawn("its answer about its profiles", [&rig] {
        rig.lanProfiles.opening(app::LanProfiles::pageOf("den"));
    });

    rig.controller.openCategory("buttons");
    rig.frame();
    expect(!rig.rowOf("mapping.mouseMode").on, "the game has no mouse mode");
    rig.mouse.showSetup("game");
    expect(rig.rowOf("mapping.mouseMode").on, "its setup window turns it on");
    rig.mouse.choose("game", false);
    expect(!rig.rowOf("mapping.mouseMode").on, "a choice by hand turns it off");

    rig.controller.openCategory("profiles");
    rig.frame();
    std::string error;
    const std::string first = rig.profiles.first().id;
    bool renamed = false;
    std::thread{[&] {
        renamed = rig.profiles.rename(first, "Ana", error);
    }}.join();
    expect(renamed, "renamed off the loop");
    rig.frame();
    expect(rig.rowOf("profiles.name." + first).value == "Ana", "the new name shows");
}

/// The volume keys act outside Settings: the Audio page's slider follows the volume itself.
void theVolumeRowFollowsTheVolumeKeys(const fs::path& root) {
    Rig rig{root / "volume-keys"};
    rig.controller.openCategory("audio");
    rig.screens.frame();
    expect(rig.rowOf("system.volume").level == 40, "the slider stands at the volume");
    const std::uint64_t before = rig.controller.revision();
    rig.volume.act(input::Action::VolumeUp);
    expect(rig.rowOf("system.volume").level == 45 && rig.controller.revision() != before,
           "a volume key moves the slider and has the page drawn again");
    rig.volume.act(input::Action::VolumeMute);
    expect(rig.rowOf("system.mute").on, "and mute its switch");
}

} // namespace

/// Services the screen until `done` holds, as the loop does each pass; false after five seconds.
template <class Done> bool serviceUntil(Rig& rig, Done done) {
    for (int pass = 0; pass < 2000; ++pass) {
        rig.controller.service();
        if (done()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    return false;
}

bool saidSomething(const Rig& rig, const std::string& part, bool error) {
    return std::ranges::any_of(rig.said, [&](const Said& said) {
        return said.error == error && said.text.find(part) != std::string::npos;
    });
}

/// A theme folder holding only its manifest.
void writeTheme(const fs::path& folder, const std::string& name) {
    fs::create_directories(folder);
    std::ofstream{folder / "theme.json"} << R"({"name": ")" << name << R"(", "note": "Test art"})";
}

/// iiSU's starter pack: cards only.
std::string iisuStarterPack() {
    return test::zipfixture::buildZip({{"platforms/gc.webp", "RIFF card", false, {}}});
}

/// iiSU's release APK: cards and sounds.
std::string iisuRelease() {
    return test::zipfixture::buildZip(
        {{"assets/iiSU_StarterPack.zip", iisuStarterPack(), false, {}},
         {"assets/Navigation.wav", "RIFF tick", false, {}}});
}

/// Places `bytes` as `name` in the iiSU folder of the rig's themes.
void placeIisu(Rig& rig, const std::string& name, const std::string& bytes) {
    const fs::path folder = rig.config.home / "user-themes" / "iiSU";
    fs::create_directories(folder);
    std::ofstream{folder / name, std::ios::binary} << bytes;
}

/// Settings > Artwork: the console art theme is the default until the player steps it; the
/// shipped themes come first, then iiSU's while its file is placed, then the player's own.
void consoleThemeIsChosen(const fs::path& root) {
    Rig rig{root};
    writeTheme(rig.config.home / "shipped-themes" / "drawings", "Drawings");
    writeTheme(rig.config.home / "shipped-themes" / "photos", "Photos");
    writeTheme(rig.config.home / "user-themes" / "mine", "Mine");
    placeIisu(rig, "other.apk",
              test::zipfixture::buildZip({{"assets/other.png", "png", false, {}}}));
    rig.controller.open();
    rig.enter("Artwork");
    const ui::SettingsRow art = rig.rowOf("artwork.consoleart");
    expect(art.choices == std::vector<std::string>{"Photos", "Drawings", "Mine"} &&
               art.choices[art.chosen] == "Photos" && art.note == "Test art",
           "the default theme leads and another app's APK offers no iiSU theme");

    placeIisu(rig, "iiSU_StarterPack.zip", iisuStarterPack());
    rig.controller.refresh();
    expect(rig.rowOf("artwork.consoleart").choices ==
               std::vector<std::string>{"Photos", "Drawings", "iiSU", "Mine"},
           "iiSU's file placed offers its theme after the shipped ones");
    rig.screens.frame();
    rig.focus("artwork.consoleart");
    rig.pick(1);
    expect(rig.onDisk().consoleTheme == "drawings" && rig.consoleArtChanges == 1,
           "stepping keeps the next theme");
    rig.pick(1);
    const ui::SettingsRow chosen = rig.rowOf("artwork.consoleart");
    expect(rig.onDisk().consoleTheme == "iisu" && chosen.choices[chosen.chosen] == "iiSU" &&
               chosen.note == "iiSU's, from iiSU_StarterPack.zip" && rig.consoleArtChanges == 2,
           "iiSU's theme is chosen straight away, naming its file");
    rig.pick(1);
    expect(rig.onDisk().consoleTheme == "user/mine", "the player's own theme follows");
    rig.pick(1);
    expect(rig.onDisk().consoleTheme.empty() && rig.consoleArtChanges == 4,
           "and the default comes round again");
}

/// Settings > Appearance: Interface theme offers the shipped themes, the default first, then the
/// player's own; one that breaks the format is left out, and the choice opens as the current theme.
void interfaceThemeIsChosen(const fs::path& root) {
    Rig rig{root};
    const fs::path own = rig.config.home / "interface-themes";
    fs::create_directories(own / "mine");
    std::ofstream{own / "mine" / "theme.json"}
        << R"({"format": 1, "name": "Mine", "note": "ours", "palette": {"accent": "#F0C020"}})";
    fs::create_directories(own / "broken");
    std::ofstream{own / "broken" / "theme.json"} << R"({"format": 1, "name": "Broken", "x": 1})";
    rig.controller.open();
    rig.enter("Appearance");
    const ui::SettingsRow themes = rig.rowOf("appearance.interfacetheme");
    expect(!themes.choices.empty() && themes.choices.front() == "Backlit" &&
               themes.choices.back() == "Mine" && themes.chosen == 0,
           "Backlit leads and is chosen, the player's own theme is offered, a broken one not");
    rig.preferences.values().interfaceStyles.clear();
    expect(rig.interfaceThemeSettings.style() == config::InterfaceStyle::Showcase,
           "Backlit starts in Showcase");
    rig.preferences.values().interfaceSounds = settings::SoundSet::Pluck;
    rig.focus("appearance.interfacetheme");
    rig.pick(-1);
    expect(!rig.onDisk().interfaceSounds, "choosing a theme gives its sounds back to it");
    expect(rig.onDisk().interfaceTheme == "user/mine" && rig.themeChanges == 1 &&
               rig.interfaceThemeSettings.current()->name == "Mine" &&
               rig.rowOf("appearance.interfacetheme").note == "ours",
           "Left wraps to the player's theme, which is the one in force");
    rig.pick(1);
    expect(rig.onDisk().interfaceTheme.empty() &&
               rig.interfaceThemeSettings.current()->id == "backlit",
           "Right wraps back to the default, kept as no choice");
    rig.focus("appearance.darkmode");
    expect(rig.rowOf("appearance.darkmode").on, "Backlit starts on its dark side");
    rig.act(Button::A);
    expect(rig.onDisk().darkMode == false && !rig.rowOf("appearance.darkmode").on &&
               rig.interfaceThemeSettings.current()->side == opensu::theme::Side::Light,
           "Dark mode turns off, on disk and in the theme in force");
    rig.act(Button::A);
    rig.focus("appearance.interfacetheme");
    rig.pick(-1);
    expect(!rig.interfaceThemeSettings.darkModeRow() && rig.onDisk().darkMode == true,
           "a theme with a single look has no such row, and the choice is kept");
    rig.pick(1);
    rig.preferences.values().interfaceTheme = "glass-dark";
    rig.preferences.values().darkMode.reset();
    const std::optional<ui::SettingsRow> darkMode = rig.interfaceThemeSettings.darkModeRow();
    expect(rig.interfaceThemeSettings.current()->id == "glass" &&
               rig.interfaceThemeSettings.current()->side == opensu::theme::Side::Dark &&
               darkMode && darkMode->on,
           "a former dark theme's choice is its theme with Dark mode on");
    rig.preferences.values().interfaceTheme.clear();
    expect(rig.rowOf("appearance.gamecolours").on && rig.interfaceThemeSettings.gameColours(),
           "the screen takes the games' colours at first");
    rig.focus("appearance.gamecolours");
    const int changes = rig.themeChanges;
    rig.act(Button::A);
    expect(!rig.onDisk().gameColours && !rig.interfaceThemeSettings.gameColours() &&
               rig.themeChanges == changes + 1,
           "Colour from the game turns off, at once and on disk");
    rig.preferences.values().gameColours = true;
    rig.preferences.values().interfaceTheme = "user/mine";
    expect(!rig.interfaceThemeSettings.gameColours() &&
               !rig.interfaceThemeSettings.gameColoursRow(),
           "a player's theme with its own accent keeps its colours, with no row for it");
}

/// Settings > Audio: Interface sounds offer the theme's, openSU's three sets, and iiSU's only
/// once its release is placed; a starter pack holds no sounds, so it adds none. Menu music is a
/// switch.
void interfaceSoundsAreChosen(const fs::path& root) {
    Rig rig{root};
    fs::create_directories(rig.config.home);
    placeIisu(rig, "iiSU_StarterPack.zip", iisuStarterPack());
    rig.controller.open();
    rig.enter("Audio");
    const ui::SettingsRow sounds = rig.rowOf("audio.interfacesounds");
    expect(sounds.choices == std::vector<std::string>{"Theme's", "Marimba", "Glass", "Pluck"} &&
               sounds.chosen == 0 && sounds.note == "As Backlit brings them",
           "with no sounds placed the theme's and " OPENSU_DISPLAY_NAME
           "'s sets are offered, the theme's "
           "chosen");
    rig.focus("audio.interfacesounds");
    rig.pick(1);
    rig.pick(1);
    expect(rig.onDisk().interfaceSounds == settings::SoundSet::Glass && rig.soundChanges == 2 &&
               rig.rowOf("audio.interfacesounds").note == OPENSU_DISPLAY_NAME "'s own sounds",
           "Right takes Marimba, then Glass");

    placeIisu(rig, "iiSU-Alpha-7.4.apk", iisuRelease());
    rig.controller.refresh();
    rig.screens.frame();
    rig.focus("audio.interfacesounds");
    rig.pick(1);
    rig.pick(1);
    const ui::SettingsRow chosen = rig.rowOf("audio.interfacesounds");
    expect(rig.onDisk().interfaceSounds == settings::SoundSet::Iisu && chosen.choices.size() == 5 &&
               chosen.choices[chosen.chosen] == "iiSU" &&
               chosen.note == "iiSU's, from iiSU-Alpha-7.4.apk" && rig.soundChanges == 4,
           "the release placed offers iiSU's sounds after Pluck, which are taken");
    rig.pick(1);
    expect(!rig.onDisk().interfaceSounds && rig.soundChanges == 5,
           "the choice wraps to the theme's");
    rig.pick(-1);
    expect(rig.onDisk().interfaceSounds == settings::SoundSet::Iisu && rig.soundChanges == 6,
           "Left steps back to iiSU's");

    const ui::SettingsRow music = rig.rowOf("audio.menumusic");
    expect(music.kind == ui::RowKind::Toggle && !music.on &&
               music.note == "Backlit brings no music",
           "Menu music is off, and the default theme brings none");
    rig.focus("audio.menumusic");
    rig.act(Button::A);
    expect(rig.onDisk().menuMusic && rig.rowOf("audio.menumusic").on && rig.soundChanges == 7,
           "A turns the menu music on");
}

/// Settings > Profiles: one profile, played as; Add profile names a second, whose picture steps
/// and which Play as makes the one played as.
void profilesAreAddedAndPlayedAs(const fs::path& root) {
    Rig rig{root};
    rig.controller.open();
    rig.enter("Profiles and saves");
    const std::string first = rig.profiles.first().id;
    expect(rig.rowOf("profiles.play." + first).kind == ui::RowKind::Info &&
               rig.rowOf("profiles.name." + first).value == "Player 1",
           "the first profile is the one played as");
    rig.focus("profiles.add");
    rig.act(Button::A);
    expect(rig.pad.isOpen() && rig.field(ui::EntryScreen::fieldId) != nullptr,
           "Add profile opens a card with the keyboard up");
    rig.typeAndSubmit("Ana");
    const std::vector<profiles::Profile> all = rig.profiles.all();
    expect(all.size() == 2 && all[1].name == "Ana" && all[1].picture == 1 &&
               saidSomething(rig, "Added Ana", false),
           "it adds Ana with the next picture");
    const std::string ana = all[1].id;
    rig.focus("profiles.picture." + ana);
    rig.pick(-1);
    expect(rig.profiles.find(ana).value_or(profiles::Profile{}).picture == 0 &&
               rig.rowOf("profiles.picture." + ana).chosen == 0,
           "Left steps the picture back");
    rig.focus("profiles.play." + ana);
    rig.act(Button::A);
    expect(rig.profiles.active().id == ana &&
               rig.rowOf("profiles.play." + ana).kind == ui::RowKind::Info &&
               rig.rowOf("profiles.play." + first).kind == ui::RowKind::Action,
           "Play as makes Ana the one played as");
}

constexpr const char* steamGridDbKey = "0123456789abcdef0123456789abcdef";

/// Settings > Artwork: a key typed in is kept owner-only and handed to the source; Disconnect
/// forgets it; a typed line that is not a key is refused.
void steamGridDbKeyIsEnteredAndForgotten(const fs::path& root) {
    Rig rig{root};
    rig.controller.open();
    rig.enter("Artwork");
    expect(serviceUntil(rig,
                        [&] {
                            return rig.rowOf("artwork.steamgriddb").value == "Not connected";
                        }),
           "with no saved key SteamGridDB is not connected");
    rig.focus("artwork.steamgriddb.enter");
    rig.act(Button::A);
    const gpu2d::ui::TextField* key = rig.field(ui::EntryScreen::fieldId);
    expect(rig.artworkSettings.typing() && rig.pad.isOpen() && key != nullptr && key->masked(),
           "Enter a key opens a masked field with the keyboard up");
    rig.typeAndSubmit("not a key");
    expect(!rig.artworkSettings.typing() && !rig.pad.isOpen(), "Submit closes the card");
    expect(serviceUntil(rig,
                        [&] {
                            return saidSomething(rig, "isn't a SteamGridDB key", true);
                        }),
           "a line that is not a key is refused");

    rig.focus("artwork.steamgriddb.enter");
    rig.act(Button::A);
    rig.typeAndSubmit(std::string{" "} + steamGridDbKey + "\n");
    expect(serviceUntil(rig,
                        [&] {
                            return rig.rowOf("artwork.steamgriddb").value == "Connected";
                        }),
           "a pasted key connects, its spaces dropped");
    expect(rig.rowOf("artwork.steamgriddb").note == "Key kept in a private file",
           "the row says where the key is");
    const fs::path kept = rig.config.configDir / "secrets" / "steamgriddb-api-key";
    expect(fs::status(kept).permissions() == (fs::perms::owner_read | fs::perms::owner_write),
           "the key file is the owner's alone");
    expect(rig.steamGridDb.connected(), "the source has the key");
    expect(rig.artworkRequests == 1 && saidSomething(rig, "SteamGridDB connected", false),
           "artwork is asked for again");
    for (const Said& said : rig.said) {
        expect(said.text.find(steamGridDbKey) == std::string::npos, "the key is never shown");
    }

    rig.focus("artwork.steamgriddb.disconnect");
    rig.act(Button::A);
    expect(rig.top() == "dialog" && rig.steamGridDb.connected(),
           "Disconnect asks first and keeps the key meanwhile");
    rig.focus("dialog/1");
    rig.act(Button::A);
    expect(serviceUntil(rig,
                        [&] {
                            return rig.rowOf("artwork.steamgriddb").value == "Not connected";
                        }),
           "Disconnect ends the connection");
    expect(!fs::exists(kept) && !rig.steamGridDb.connected(), "and forgets the key");
    expect(rig.artworkRequests == 2, "artwork is asked for again without it");
}

/// A key kept by an earlier run is read back at start.
void steamGridDbKeyIsReadBack(const fs::path& root) {
    {
        const secrets::SecretStore secrets{root / "config" / "secrets", false};
        std::string error;
        expect(secrets.save("steamgriddb-api-key", "key", steamGridDbKey, error).has_value(),
               "a key is kept");
    }
    Rig rig{root};
    rig.controller.open();
    rig.enter("Artwork");
    expect(serviceUntil(rig,
                        [&] {
                            return rig.rowOf("artwork.steamgriddb").value == "Connected";
                        }),
           "the kept key connects at start");
    expect(rig.steamGridDb.connected(), "and goes to the source");
}

/// Where nothing opens a page there is no Connect; a key is still typed in, and Connect from Choose
/// artwork asks for it.
void steamGridDbWithoutABrowserTakesAKey(const fs::path& root) {
    Rig rig{root, true, 1, ""};
    rig.controller.open();
    rig.enter("Artwork");
    expect(serviceUntil(rig,
                        [&] {
                            return rig.rowOf("artwork.steamgriddb").value == "Not connected";
                        }),
           "not connected");
    for (const ui::SettingsRow& row : rig.rows()) {
        expect(row.id != "artwork.steamgriddb.connect", "Connect is not offered");
    }
    expect(rig.rowOf("artwork.steamgriddb.enter").note.find("browser") == std::string::npos,
           "Enter a key promises no page");
    rig.artworkSettings.connect();
    expect(rig.artworkSettings.typing(), "connecting asks for the key at once");
    rig.typeAndSubmit(steamGridDbKey);
    expect(serviceUntil(rig,
                        [&] {
                            return rig.rowOf("artwork.steamgriddb").value == "Connected";
                        }),
           "the typed key connects");
}

/// Connect with no Steam to ask opens SteamGridDB's page in the browser and the keyboard.
void steamGridDbWithoutSteamAsksForTheKey(const fs::path& root) {
    Rig rig{root};
    rig.controller.open();
    rig.enter("Artwork");
    expect(serviceUntil(rig,
                        [&] {
                            return rig.rowOf("artwork.steamgriddb").value == "Not connected";
                        }),
           "not connected");
    rig.focus("artwork.steamgriddb.connect");
    rig.act(Button::A);
    expect(serviceUntil(rig,
                        [&] {
                            return rig.artworkSettings.typing();
                        }),
           "without Steam the keyboard opens for the key");
    expect(saidSomething(rig, "Steam is not available", false), "the player hears why");
    rig.frame();
    rig.screens.navigator.act(gpu2d::ui::Action::Back);
    rig.frame();
    expect(!rig.artworkSettings.typing() && !rig.pad.isOpen(), "Escape closes it");
}

/// Connect through a running Steam: the key is read from SteamGridDB's page in Steam's browser.
void steamGridDbThroughSteam(const fs::path& root) {
    test::FakeSteam* self = nullptr;
    test::FakeSteam steam{[&self](const std::string& expression) {
        if (expression.find("ExecuteSteamURL") != std::string::npos) {
            self->putPage("VIEW", "https://www.steamgriddb.com/login");
        }
        return nlohmann::json(true);
    }};
    self = &steam;
    steam.answerPages([&steam](const std::string& page, const std::string&) -> nlohmann::json {
        if (steam.pageUrl(page) == "https://www.steamgriddb.com/profile/preferences/api") {
            return {{"state", "key"}, {"key", steamGridDbKey}};
        }
        steam.putPage(page, "https://www.steamgriddb.com/profile/preferences/api");
        return {{"state", "navigating"}};
    });
    Rig rig{root, true, steam.port()};
    // Normal: the desktop's Steam, whose DevTools answer.
    rig.steamGate.setOwnsClient(false);
    rig.controller.open();
    rig.enter("Artwork");
    expect(serviceUntil(rig,
                        [&] {
                            return rig.rowOf("artwork.steamgriddb").value == "Not connected";
                        }),
           "not connected");
    rig.focus("artwork.steamgriddb.connect");
    rig.act(Button::A);
    expect(rig.rows().size() == 3 && rig.rowOf("artwork.steamgriddb.cancel").label == "Cancel",
           "while Steam signs in the page offers Cancel");
    expect(serviceUntil(rig,
                        [&] {
                            return rig.rowOf("artwork.steamgriddb").value == "Connected";
                        }),
           "the key read through Steam connects");
    expect(rig.steamGridDb.connected() && steam.closed() == std::vector<std::string>{"VIEW"},
           "the key is handed on and Steam's view closed");
}

/// Connect with openSU's own Steam kept out by a desktop Steam: the reason, not the browser.
void steamGridDbBlockedSteamSaysWhy(const fs::path& root) {
    Rig rig{root, true, 9};
    rig.steamGate.set(launch::SteamState::Blocked);
    rig.controller.open();
    rig.enter("Artwork");
    expect(serviceUntil(rig,
                        [&] {
                            return rig.rowOf("artwork.steamgriddb").value == "Not connected";
                        }),
           "not connected");
    rig.focus("artwork.steamgriddb.connect");
    rig.act(Button::A);
    expect(serviceUntil(rig,
                        [&] {
                            return saidSomething(rig, "running on the desktop", true);
                        }),
           "the player hears that the desktop's Steam is in the way");
    expect(!rig.artworkSettings.typing() &&
               rig.rowOf("artwork.steamgriddb").value == "Not connected",
           "no key is asked for and the default browser stays shut");
}

/// Settings > Play online's ZeroTier switch turns the saved setting over, and back.
void zeroTierIsTurnedOffAndOn(const fs::path& root) {
    Rig rig{root};
    rig.controller.open();
    rig.enter("Play online");
    if (!online::ZeroTier::built()) {
        expect(std::ranges::none_of(rig.rows(),
                                    [](const ui::SettingsRow& row) {
                                        return row.id == "online.zerotier";
                                    }),
               "a build without ZeroTier has no switch for it");
        return;
    }
    const ui::SettingsRow before = rig.rowOf("online.zerotier");
    expect(before.kind == ui::RowKind::Toggle && before.label == "ZeroTier" && before.on &&
               before.note == "A second way through when two routers block a game",
           "ZeroTier is on until the player turns it off, and its row says what it is for");
    rig.focus("online.zerotier");
    rig.act(Button::A);
    expect(!rig.preferences.values().onlineZeroTier && !rig.onDisk().onlineZeroTier &&
               !rig.rowOf("online.zerotier").on &&
               rig.rowOf("online.zerotier").note == "Games online connect directly only",
           "A turns ZeroTier off, saved, and the row says games connect directly");
    expect(rig.rowOf("online.fallback").note.find("turn ZeroTier on here") != std::string::npos,
           "and what to do when two routers block a game names the switch");
    rig.act(Button::A);
    expect(rig.onDisk().onlineZeroTier && rig.rowOf("online.zerotier").on,
           "A again turns it back on, saved");
}

/// About's Updates row reads what is newer and opens the Updates screen on A.
void aboutOpensUpdates(const fs::path& root) {
    Rig rig{root};
    rig.controller.open();
    rig.enter("About");
    const ui::SettingsRow row = rig.rowOf("about.updates");
    expect(row.kind == ui::RowKind::Action && row.label == "Updates" &&
               row.note == "Games and emulators" && row.value == "Nothing to update",
           "About has an Updates row saying what it updates and what is newer");
    rig.focus("about.updates");
    rig.act(Button::A);
    expect(rig.updatesOpened == 1, "A on it opens the Updates screen");
}

/// View on a Settings row adds it to Quick settings or takes it out, and the hint says which.
void viewPinsARowToQuickSettings(const fs::path& root) {
    Rig rig{root / "pin"};
    rig.controller.open();
    rig.act(Button::A);
    rig.focus("pinDock");
    const auto hint = [&rig] {
        for (const gpu2d::ui::Hint& shown : rig.screens.navigator.top()->hints()) {
            if (std::ranges::find(shown.keys, gpu2d::ui::Action::Options) !=
                std::ranges::end(shown.keys)) {
                return shown.label;
            }
        }
        return std::string{};
    };
    expect(hint() == "Add to Quick settings", "View offers to add a switch");
    rig.act(Button::Select);
    const settings::QuickPin pin{"appearance", "pinDock", ""};
    expect(rig.quickLayout.pinned(pin) && rig.onDisk().quickSettings.has_value() &&
               !rig.said.empty() &&
               rig.said.back().text == "Pin navigation bar added to Quick settings",
           "View adds it, kept, and says so");
    expect(hint() == "Remove from Quick settings", "then offers to take it out");
    rig.act(Button::Select);
    expect(!rig.quickLayout.pinned(pin), "and View takes it out");
    rig.focus("appearance.interfacetheme");
    expect(!hint().empty(), "a choice can be held too");
}

/// A game a store here installs is not copied from a paired openSU as well.
void aCopyWaitsForNoInstall(const fs::path& root) {
    Rig rig{root / "copy"};
    library::Game game;
    game.source = library::Source::Remote;
    game.hostId = "den-id";
    game.id = "lan:den-id:steam:220";
    game.sourceId = "steam:220";
    game.title = "Half-Life 2";
    expect(!rig.lanRoms.copyHere(game) && !rig.lanRoms.copying(game.id) && !rig.said.empty() &&
               rig.said.back().text == "Half-Life 2 is already being installed on this device",
           "the copy is refused, and the player told why");
}

/// Settings › System › Browser lists the shortcuts, adds, points and removes one, and Quick
/// settings' rows open them for the game in front.
void browserShortcutsAreKeptAndOpened(const fs::path& root) {
    if (!app::hasWebBrowser()) {
        return;
    }
    Rig rig{root};
    const auto offered = [&rig] {
        std::vector<std::string> names;
        for (const ui::SettingsRow& row : rig.browserShortcuts.quickRows()) {
            names.push_back(row.label);
        }
        return names;
    };
    expect(offered().empty(), "with no game, none that needs one is offered");
    rig.playing.emplace();
    rig.playing->source = library::Source::Rom;
    rig.playing->title = "Tyrian 2000";
    expect(offered() == std::vector<std::string>{"Search the web", "Search its wiki"},
           "a ROM has no store page");
    rig.browserShortcuts.run(rig.browserShortcuts.quickRows().back().id, 0);
    expect(rig.opened == std::vector<std::string>{"https://duckduckgo.com/?q=Tyrian%202000+wiki"},
           "one opens its address for the game");

    rig.controller.open();
    rig.enter("Browser");
    rig.focus("browser.add");
    rig.act(Button::A);
    rig.typeAndSubmit("Maps");
    rig.typeAndSubmit("not an address");
    expect(!rig.said.empty() && rig.said.back().error && rig.top() == "browser-shortcut",
           "text that is no address is refused, and the card stays");
    rig.typeAndSubmit("maps.example.org/{game}");
    const auto kept = rig.onDisk().browserShortcuts;
    expect(kept && kept->size() == 4 &&
               kept->back() == settings::BrowserShortcut{"Maps", "https://maps.example.org/{game}"},
           "a new one is kept after the ones there");
    expect(offered().back() == "Maps", "and offered");

    rig.focus("browser.shortcut.0");
    rig.act(Button::A);
    rig.focus("browser.remove.0");
    rig.act(Button::A);
    rig.focus("dialog/1");
    rig.act(Button::A);
    expect(rig.pageId() == "browser" && offered().front() == "Search its wiki",
           "one removed leaves with its page");
    rig.focus("browser.restore");
    rig.act(Button::A);
    rig.focus("dialog/1");
    rig.act(Button::A);
    expect(!rig.onDisk().browserShortcuts && offered().size() == 2, "the first ones come back");
}

int main() try {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "settings_controller"};
    const fs::path& root = scratch.path();
    categoriesFollowTheSavedSettings(root);
    theRowsFollowWhatIsSaved(root);
    theRowsFollowTheirOwners(root);
    theVolumeRowFollowsTheVolumeKeys(root);
    theInterfaceStyleIsPickedFromItsPictures(root);
    eachThemeHasItsStyles(root);
    groupsHoldTheirPages(root);
    aDeviceChangeIsItsPagesOwn(root);
    findNamesCategoriesAndRows(root);
    pagesFollowTheIntegrations(root);
    streamingHasItsOwnPage(root);
    leavingJustCloses(root);
    togglesChoicesAndSliderPersist(root);
    viewPinsARowToQuickSettings(root);
    backAndStartLeave(root);
    theTabsGoOnPastSettings(root);
    installFoldersPersistPerStore(root);
    refusedFoldersStayOpen(root);
    typedPathIsValidated(root);
    theFirstRomFolderKeepsThoseFound();
    rootsAreAddedAndReset(root);
    if (!library::addGameOffer().empty()) {
        oneGameFolderIsRemoved(root);
    }
    oneRomFolderIsRemoved(root);
    aRemovedFolderGivesItsGrantBack(root);
    hiddenAndEmulatorsReset(root);
    theKeyboardsSizeIsASliderOnControllers(root);
    shortcutsAreListedAddedAndRemoved(root);
    guideChordsOpenOnTheMappingCard(root);
    theGuideButtonsActionsAreSetOnControllers(root);
    mappingsAreReachedFromControllers(root);
    steamLibrariesWhileSteamRuns(root / "steam");
    pluginsAskBeforeTheyRun(root / "plugins");
    wineRunnerIsPicked(root / "wine");
    consoleThemeIsChosen(root / "console-art");
    interfaceSoundsAreChosen(root / "interface-sounds");
    interfaceThemeIsChosen(root / "interface-theme");
    steamGridDbKeyIsEnteredAndForgotten(root / "steamgriddb");
    steamGridDbKeyIsReadBack(root / "steamgriddb-kept");
    steamGridDbWithoutSteamAsksForTheKey(root / "steamgriddb-no-steam");
    steamGridDbWithoutABrowserTakesAKey(root / "steamgriddb-no-browser");
    steamGridDbThroughSteam(root / "steamgriddb-steam");
    steamGridDbBlockedSteamSaysWhy(root / "steamgriddb-blocked");
    profilesAreAddedAndPlayedAs(root / "profiles");
    zeroTierIsTurnedOffAndOn(root / "zerotier");
    aboutOpensUpdates(root / "about-updates");
    browserShortcutsAreKeptAndOpened(root / "browser");
    aCopyWaitsForNoInstall(root);
    std::printf("settings_controller: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
