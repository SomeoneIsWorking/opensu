// settings_controller — the Settings screen's contents and what its rows do. Builds the categories
// and the pages their rows open from the saved preferences (every user-meaningful setting
// opensu keeps, and the environment's defaults they override), acts on a row by its id, and
// keeps each change through `Preferences`, the one owner of the settings file. The screens
// themselves
// (`SettingsScreen`, `SettingsSubPage`) are interface-toolkit screens on the shell's stack; folder
// rows go through `PathEditor`.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"
#include "gpu2d/ui/screen.hpp"

#include "achievement_settings.hpp"
#include "agent_access.hpp"
#include "artwork_settings.hpp"
#include "audio/sdl_sound_player.hpp"
#include "browser_shortcuts.hpp"
#include "config/config.hpp"
#include "devices_controller.hpp"
#include "emulator_settings.hpp"
#include "game_folder_settings.hpp"
#include "gamepad/event.hpp"
#include "input/shortcuts.hpp"
#include "integration_settings.hpp"
#include "integrations_in_force.hpp"
#include "interface_sound_settings.hpp"
#include "interface_theme_settings.hpp"
#include "lan_profiles.hpp"
#include "lan_roms.hpp"
#include "lan_settings.hpp"
#include "layer_settings.hpp"
#include "layered_settings.hpp"
#include "library/library_query.hpp"
#include "mapping_editor.hpp"
#include "notification_settings.hpp"
#include "observe/follows.hpp"
#include "observe/observable.hpp"
#include "online_play.hpp"
#include "path_editor.hpp"
#include "plugin_settings.hpp"
#include "preferences.hpp"
#include "profile_settings.hpp"
#include "quick_layout.hpp"
#include "rom_folder_settings.hpp"
#include "save_settings.hpp"
#include "search_scope.hpp"
#include "settings/install_folders.hpp"
#include "settings_pages.hpp"
#include "shelf_options.hpp"
#include "shortcut_editor.hpp"
#include "shortcut_settings.hpp"
#include "steam_library_settings.hpp"
#include "system_controls.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_stack.hpp"
#include "ui/setting_row.hpp"
#include "wii_remote_settings.hpp"
#include "wine_settings.hpp"

namespace opensu::app {

/// About's row that opens the Updates screen.
inline constexpr std::string_view updatesRowId = "about.updates";

/// A category or row of Settings whose name matches a search.
struct SettingHit {
    std::string category;
    /// Empty for the category itself.
    std::string row;
    std::string label;
    /// Where it is: "Settings", or "Settings › <category> › <page>…".
    std::string where;
    /// The pages opened from the category down to the one holding the row; empty for a row on
    /// the category itself.
    std::vector<std::string> pages;
};

class SettingsController final : public ui::RowActions {
  public:
    /// What the screen asks of the shell app.
    struct Hooks {
        /// Gives the screen the layout, pin, icon size, scroll mode, sound, keyboard and hosted
        /// games settings the preferences now hold.
        std::function<void()> applyLayout;
        /// Reads the stores again.
        std::function<void()> reloadCatalog;
        /// Where each store installs when no folder is set, as far as it is known now.
        std::function<settings::StoreFolders()> storeFolders;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// The ROM folders were changed: the catalog reads them from now on.
        std::function<void()> libraryFoldersChanged;
        /// The Guide menu is under Settings, which closing must leave open.
        std::function<bool()> overGuide;
        /// Opens the Updates screen over Settings.
        std::function<void()> openUpdates;
        /// What About's Updates row reads: what is newer, if anything.
        std::function<std::string()> updatesSummary;
        /// What the Updates screen updates here, the row's note.
        std::function<std::string()> updatesCover;
        /// Opens the search card on a menu alone: Settings, or a game settings editor it opens.
        OpenSearch search;
        /// What is connected (Wi-Fi, Bluetooth, controllers, sound, screens); empty leaves its
        /// rows out.
        std::function<DevicesController*()> devices;
        /// Opens Get more themes over Settings.
        std::function<void()> openThemes;
        /// How many themes from there have a newer version.
        std::function<std::size_t()> themeUpdates;
        /// The ROMs left out of the library because they are damaged.
        std::function<std::vector<std::filesystem::path>()> damagedRoms;
    };

    /// What the rows act on besides the preferences.
    struct Services {
        PathEditor& paths;
        ShortcutEditor& shortcutEditor;
        EmulatorSettings& emulators;
        LayerSettings& layers;
        LayeredSettings& layered;
        SteamLibrarySettings& steamLibraries;
        PluginSettings& plugins;
        ShortcutSettings& shortcutPages;
        BrowserShortcuts& browser;
        MappingEditor& mappings;
        WineSettings& wine;
        IntegrationSettings& integrations;
        ArtworkSettings& artwork;
        AchievementSettings& achievements;
        InterfaceSoundSettings& interfaceSounds;
        InterfaceThemeSettings& interfaceThemes;
        LanSettings& lan;
        LanRoms& lanRoms;
        LanProfiles& lanProfiles;
        OnlinePlay& online;
        SaveSettings& saves;
        ProfileSettings& profiles;
        ShelfOptions& shelf;
        WiiRemoteSettings& wiiRemotes;
        /// Volume, brightness, the power profile, the interface size, the night light, the
        /// screen's turn and the stick lights.
        SystemControls& system;
        /// Whether agents may use this device; null where none could (no control channel).
        AgentAccess* agents;
        NotificationSettings& notifications;
        /// What Quick settings holds, which View on a row adds to or takes from.
        QuickLayoutEditor& quick;
        /// Which pages and rows show: those of the integrations in force.
        const IntegrationsInForce& inForce;
        /// Where the category tabs' icons come from.
        ui::ScreenImages& images;
    };

    /// The Settings screens go on `navigator`'s stack, under `chrome`; `defaults` is the
    /// environment's configuration, which the settings override.
    SettingsController(gpu2d::ui::Navigator& navigator, const ui::Chrome& chrome, Services services,
                       audio::SdlSoundPlayer& sounds, Preferences& preferences,
                       const config::Config& defaults, Hooks hooks)
        : navigator_{navigator}, chrome_{chrome}, paths_{services.paths},
          shortcutEditor_{services.shortcutEditor}, emulators_{services.emulators},
          layers_{services.layers}, layered_{services.layered},
          steamLibraries_{services.steamLibraries}, plugins_{services.plugins},
          shortcutPages_{services.shortcutPages}, browser_{services.browser},
          mappings_{services.mappings}, wine_{services.wine}, integrations_{services.integrations},
          artwork_{services.artwork}, achievements_{services.achievements},
          interfaceSounds_{services.interfaceSounds}, interfaceThemes_{services.interfaceThemes},
          lan_{services.lan}, online_{services.online}, lanRoms_{services.lanRoms},
          lanProfiles_{services.lanProfiles}, saves_{services.saves}, profiles_{services.profiles},
          shelf_{services.shelf}, wiiRemotes_{services.wiiRemotes}, system_{services.system},
          agents_{services.agents}, notifications_{services.notifications}, quick_{services.quick},
          inForce_{services.inForce}, images_{services.images}, sounds_{sounds},
          preferences_{preferences}, defaults_{defaults}, hooks_{std::move(hooks)} {
    }

    /// Where the category tabs' icons come from.
    [[nodiscard]] ui::ScreenImages& images() noexcept {
        return images_;
    }

    /// The categories and their rows, and the rows of every page they open, whose label matches
    /// `text`, best first: a name that starts with it, then one with a word that does, then one
    /// that holds it.
    [[nodiscard]] std::vector<SettingHit> find(std::string_view text);
    /// `find`'s hits as lines of the search card.
    [[nodiscard]] std::vector<SearchResult> results(std::string_view text);

    /// Where LB before the first category (-1) and RB after the last (1) lead, once Settings has
    /// closed.
    using StepOut = std::function<void(int by)>;
    /// Opens the screen on its first category. Opened from Home's tabs, where it stands after the
    /// last one, it goes on among them through `out`.
    void open(StepOut out = {});
    /// Opens the screen on the category or page of a group with id `id` (the first category when
    /// there is none).
    void openCategory(const std::string& id);
    /// Opens the screen on category `id` with its row `row` focused; with `pages`, opens each of
    /// them over it in turn, `row` focused on the last.
    void openAt(const std::string& id, const std::string& row,
                const std::vector<std::string>& pages = {});
    /// Y or Search on a Settings screen: the search card over its rows alone (`results`), a
    /// result opening Settings there.
    void search();
    /// Reads again what the pages show from outside: the system, emulators, Steam and Wine.
    void reread();
    /// Closes every Settings screen at once, asking nothing.
    void close();
    [[nodiscard]] bool isOpen() const;
    /// A button while the screen is up and no chooser is over it.
    void act(gamepad::Button button);
    /// Shows the rows again after something outside the screen changed one.
    void refresh();
    /// Shows the rows again whenever `value`, which one of them reads, changes.
    template <typename T> void follow(const observe::Observable<T>& value) {
        followed_.push_back(value.subscribe([this](const T&) {
            refresh();
        }));
    }
    /// The same for a `value` only the page `page` (`device_pages.hpp`) reads: the others stay as
    /// they are.
    template <typename T>
    void follow(const observe::Observable<T>& value, const std::string& page) {
        machineFollows_[page].add(value);
    }
    /// The same for a `value` mostly of other things: only when `part`, what the page reads of it,
    /// is another.
    template <typename T, typename Part>
    void follow(const observe::Observable<T>& value, const std::string& page, Part part) {
        machineFollows_[page].add(value, std::move(part));
    }
    /// Has the machine's page `page` built again for a change no owner tells of.
    void mark(const std::string& page) {
        machineFollows_[page].mark();
    }
    /// Changes when the page `page` or the list of categories does.
    [[nodiscard]] std::uint64_t revision(const std::string& page);
    /// Changes when any page does.
    [[nodiscard]] std::uint64_t revision();
    /// The id of the category or page of a group the screen shows, also under a page of its;
    /// empty when it is closed.
    [[nodiscard]] std::string shownCategory() const;
    /// Takes what the Steam libraries' and SteamGridDB's workers finished, and reads the sensors
    /// again each second the Performance page is shown. Main loop only.
    void service();
    /// Back to the categories from any page; the trail's "Settings" level does this.
    void showCategories();
    /// The chosen category's name, then each page open over it ("Emulators › Consoles › Super
    /// Nintendo"); empty when the screen is closed.
    [[nodiscard]] std::string category() const;

    // What the screens ask.
    /// The Settings list: the pages in their order, those of a group under it (`settingsList`).
    [[nodiscard]] const std::vector<ui::SettingsCategory>& categories();
    /// Every page the list leads to by name, those in a group too.
    [[nodiscard]] const std::vector<ui::SettingsCategory>& everyPage();
    /// The category or page `id`; an empty one when there is none.
    [[nodiscard]] const ui::SettingsCategory& page(const std::string& id);
    /// The title of the page `id`.
    [[nodiscard]] std::string pageTitle(const std::string& id);
    void run(const std::string& id, int step) override;
    void setLevel(const std::string& id, int level) override;
    void openPage(const std::string& id) override;
    void secondary(const ui::SettingsRow& row) override;
    /// What View does to row `row` of page `page` ("Add to Quick settings"); empty when Quick
    /// settings cannot hold it.
    [[nodiscard]] std::string pinVerb(const std::string& page, const std::string& row);
    /// Adds row `row` of page `page` to Quick settings, or takes it out.
    void togglePin(const std::string& page, const std::string& row);
    /// Library › Add a ROM folder: the folder picker, and the folder kept and read once picked.
    void addRomFolder();
    /// Adds the ROM folder that holds the ROM or folder at `path`; false when it is neither.
    bool addRoms(const std::filesystem::path& path);
    /// Library › Add a game folder: the chooser, then the catalog read again.
    void addGameFolder();
    /// Library › Import from a PC on your network: Settings › Network › LAN, with the page
    /// `LanRoms::entry` names over it when there is one.
    void openLanImport();
    /// The Notifications page alone, over whatever shows.
    void openNotifications();
    /// Where a Library tile's Configure leads: Steam's or Epic's or GOG's page by itself, LAN for
    /// another openSU, Library's game folders for the player's own games, a console's
    /// settings.
    void configure(const library::Folder& folder);
    /// Back on the categories, or the menu button anywhere: closes Settings.
    [[nodiscard]] gpu2d::ui::Screen::BackReply leave();

  private:
    [[nodiscard]] DevicesController* devices() const {
        return hooks_.devices ? hooks_.devices() : nullptr;
    }
    /// The connected devices when the row `id` is theirs, else null.
    [[nodiscard]] DevicesController* devicesOf(const std::string& id) const;
    /// The page `page` about this machine and what is connected, built now; nothing where it has
    /// none of it. Each is built again by itself (`freshen`).
    [[nodiscard]] std::optional<ui::SettingsCategory> machinePage(std::string_view page) const;
    /// Builds the machine's page `page` again when what it reads changed.
    void freshen(const std::string& page);
    /// Marks the machine's pages that hold the row `id`.
    void markHolding(const std::string& id);
    [[nodiscard]] std::vector<ui::SettingsCategory> build() const;
    [[nodiscard]] ui::SettingsCategory appearancePage() const;
    [[nodiscard]] ui::SettingsCategory libraryPage() const;
    [[nodiscard]] ui::SettingsCategory emulatorsPage() const;
    /// Steam: its mode and controllers, then the client's libraries; through fumarole, a line.
    [[nodiscard]] ui::SettingsCategory steamPage() const;
    /// Whether Steam comes through its client.
    [[nodiscard]] bool clientSteam() const;
    /// The volume, `connected` (the outputs and microphones), then the interface's sounds.
    [[nodiscard]] ui::SettingsCategory audioPage(std::vector<ui::SettingsRow> connected) const;
    /// `connected` (the pads and what they come through), the stick lights, then the ways to
    /// the page of every controller's buttons and to pair another one.
    [[nodiscard]] ui::SettingsCategory
    controllersPage(std::vector<ui::SettingsRow> connected) const;
    /// What the buttons of every controller do, the shortcuts and the on-screen keyboard.
    [[nodiscard]] ui::SettingsCategory buttonsPage() const;
    [[nodiscard]] ui::SettingsCategory installPage() const;
    /// The profiles, then where their saves are shared.
    [[nodiscard]] ui::SettingsCategory profilesPage() const;
    /// Epic's or GOG's page, which Configure on its tile opens: its install folder.
    [[nodiscard]] ui::SettingsCategory storePage(library::Source store) const;
    /// The store's install folder and where it comes from.
    [[nodiscard]] ui::SettingsRow storeFolderRow(library::Source store) const;
    [[nodiscard]] ui::SettingsCategory aboutPage() const;
    /// Adds the rows of `shown`, and of the pages its rows open, whose label matches `needle`
    /// to `ranked`; `seen` keeps a page from being walked twice.
    void gather(const ui::SettingsCategory& shown, const SettingHit& at, std::string_view needle,
                std::vector<std::pair<int, SettingHit>>& ranked, std::set<std::string>& seen);
    /// A page a row opens, built now.
    [[nodiscard]] std::optional<ui::SettingsCategory> subPage(const std::string& id) const;
    /// Pushes the root screen on `category` (its row `row` focused, if given), after reading what
    /// the categories show.
    void show(const std::string& category, const std::string& row = {}, StepOut out = {});
    /// Opens page `id` by itself, over what is shown, without the categories under it.
    void openAlone(const std::string& id);
    /// Closes Settings with iiSU's Close sound.
    void closeAll();
    /// Takes Settings' screens off the stack, and all above the Guide or the root under them.
    void dropScreens();
    /// Keeps the preferences and shows the change.
    void changed();
    void runLibrary(const std::string& id, int step);
    void chooseFolder(const std::string& id);
    void editInstallFolder(const std::string& title, const std::string& id);
    void addRoot(const std::string& id);

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    PathEditor& paths_;
    ShortcutEditor& shortcutEditor_;
    EmulatorSettings& emulators_;
    LayerSettings& layers_;
    LayeredSettings& layered_;
    SteamLibrarySettings& steamLibraries_;
    PluginSettings& plugins_;
    ShortcutSettings& shortcutPages_;
    BrowserShortcuts& browser_;
    MappingEditor& mappings_;
    WineSettings& wine_;
    IntegrationSettings& integrations_;
    ArtworkSettings& artwork_;
    AchievementSettings& achievements_;
    InterfaceSoundSettings& interfaceSounds_;
    InterfaceThemeSettings& interfaceThemes_;
    LanSettings& lan_;
    OnlinePlay& online_;
    LanRoms& lanRoms_;
    LanProfiles& lanProfiles_;
    SaveSettings& saves_;
    ProfileSettings& profiles_;
    ShelfOptions& shelf_;
    WiiRemoteSettings& wiiRemotes_;
    SystemControls& system_;
    AgentAccess* agents_;
    NotificationSettings& notifications_;
    QuickLayoutEditor& quick_;
    const IntegrationsInForce& inForce_;
    ui::ScreenImages& images_;
    audio::SdlSoundPlayer& sounds_;
    Preferences& preferences_;
    const config::Config& defaults_;
    Hooks hooks_;
    RomFolderSettings romFolders_{
        preferences_,
        defaults_,
        navigator_,
        sounds_,
        library::roms::openRomTree(),
        RomFolderSettings::Hooks{.changed =
                                     [this] {
                                         changed();
                                         hooks_.libraryFoldersChanged();
                                     },
                                 .say =
                                     [this](const std::string& text) {
                                         hooks_.say(text, false);
                                     },
                                 .damaged =
                                     [this] {
                                         return hooks_.damagedRoms
                                                    ? hooks_.damagedRoms()
                                                    : std::vector<std::filesystem::path>{};
                                     }}};
    GameFolderSettings gameFolders_{
        preferences_, navigator_, sounds_,
        GameFolderSettings::Hooks{.changed =
                                      [this] {
                                          changed();
                                          hooks_.libraryFoldersChanged();
                                      },
                                  .say =
                                      [this](const std::string& text) {
                                          hooks_.say(text, false);
                                      }}};
    /// The categories and pages as last built; emptied by `refresh`.
    /// Every page the list leads to by name, as built; the list is made of it.
    std::optional<std::vector<ui::SettingsCategory>> every_;
    std::vector<ui::SettingsCategory> categories_;
    std::map<std::string, ui::SettingsCategory, std::less<>> pages_;
    /// Counts the refreshes.
    std::uint64_t revision_{0};
    /// What each of the machine's pages reads, and how often it changed.
    std::map<std::string, observe::Follows, std::less<>> machineFollows_;
    std::map<std::string, std::uint64_t, std::less<>> machineRevisions_;
    /// Moves whenever something about the connected pads may have, for the pages of one pad.
    std::uint64_t padPagesRevision_{0};
    std::vector<observe::Subscription> followed_;
    std::chrono::steady_clock::time_point readingsRead_;
};

} // namespace opensu::app
