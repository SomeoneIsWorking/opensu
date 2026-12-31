// settings — what the player chose and opensu keeps between runs, in one JSON file under the
// config directory (`config::Config::configDir`).
#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "config/config.hpp"
#include "config/cover_behind.hpp"
#include "config/interface_style.hpp"
#include "gamepad/pad_calibration.hpp"
#include "gamepad/pad_order.hpp"
#include "gamepad/wii_pointer_range.hpp"
#include "input/keyboard_style.hpp"
#include "input/shortcuts.hpp"
#include "install_folders.hpp"
#include "integrations.hpp"
#include "keyboard_setting.hpp"
#include "library/home_choices.hpp"
#include "library/library_query.hpp"
#include "library/play_history.hpp"
#include "library/player_folders.hpp"
#include "library/port_games.hpp"
#include "library/sections.hpp"
#include "library/version_defaults.hpp"
#include "library/wine.hpp"
#include "message_notices_choice.hpp"
#include "night_light_choice.hpp"
#include "save_share_kind.hpp"
#include "sound_set.hpp"

namespace opensu::settings {

/// iiSU's icon size level bounds and default (`xmbIconSizeLevel`, navigation.md §2.2).
inline constexpr int minIconSize = 1;
inline constexpr int maxIconSize = 20;
inline constexpr int defaultIconSize = 9;

/// The HDMI inputs a TV may have.
inline constexpr int tvInputs = 4;

/// The interface scale in percent: 100 is the size the layouts are drawn at.
inline constexpr int minUiScale = 70;
inline constexpr int maxUiScale = 150;
inline constexpr int defaultUiScale = 100;
inline constexpr int uiScaleStep = 5;

/// Minutes without a touch until the screen turns off.
inline constexpr int defaultScreenOffAfter = 10;
inline constexpr int longestScreenOffAfter = 120;

/// The player's multiplier on the display's scale for `percent`: 1 at 100%.
[[nodiscard]] float uiScaleFactor(int percent) noexcept;

/// `percent` as a size the interface offers: within the range, on a step.
[[nodiscard]] int offeredUiScale(int percent) noexcept;

/// `percent` as a size the on-screen keyboard offers: within the range, on a step.
[[nodiscard]] int offeredKeyboardSize(int percent) noexcept;

inline constexpr int maxInterfaceVolume = 100;
inline constexpr int interfaceVolumeStep = 5;
/// `percent` as an offered volume of the interface's sounds, as above.
[[nodiscard]] int offeredInterfaceVolume(int percent) noexcept;

/// `percent` as an amount the touch keyboard is see-through by, as above.
[[nodiscard]] int offeredSeeThrough(int percent) noexcept;

/// What the player chose for one plugin.
struct PluginChoice {
    bool enabled{false};
    /// The permissions the player accepted (`plugin::Manifest::permissions`); a plugin whose
    /// permissions changed since does not run until they are accepted again.
    std::vector<std::string> granted;

    bool operator==(const PluginChoice&) const = default;
};

/// A Settings row the Quick settings panel holds: the page it is on and its id there.
struct QuickPin {
    std::string page;
    std::string row;
    /// The row's label when it was added, shown where this machine does not offer the row.
    std::string label;

    /// The same row, whatever label it was kept with.
    bool operator==(const QuickPin& other) const {
        return page == other.page && row == other.row;
    }
};

/// A heading on a Quick settings tab and the rows under it.
struct QuickCategory {
    std::string name;
    std::vector<QuickPin> items;

    bool operator==(const QuickCategory&) const = default;
};

/// A Quick settings tab: the icon it shows (`app::QuickIcon`'s spelling) and its categories.
struct QuickTab {
    std::string icon;
    std::vector<QuickCategory> categories;
    /// The Game tab: it shows the running game's settings, not categories of its own.
    bool game{false};

    bool operator==(const QuickTab&) const = default;
};

/// What the Quick settings panel holds, tab by tab.
struct QuickLayout {
    std::vector<QuickTab> tabs;

    bool operator==(const QuickLayout&) const = default;
};

/// A page of openSU's browser the player opens by name; `library::filledAddress` fills its address.
struct BrowserShortcut {
    std::string name;
    std::string address;

    bool operator==(const BrowserShortcut&) const = default;
};

/// The shortcuts there are until the player changes them.
[[nodiscard]] std::vector<BrowserShortcut> defaultBrowserShortcuts();

/// The most the machine may take: watts for a profile that holds a limit, warmth for all.
struct PowerCeiling {
    /// 0 for all the machine takes.
    int watts{0};
    /// The warmest the processor may get, on every profile; 0 for openSU's own figure.
    int celsius{0};

    bool operator==(const PowerCeiling&) const = default;
};

struct Settings {
    /// Whether the dock stays up on Library (iiSU `persistentNavBarOnPlatforms`, which iiSU
    /// defaults to off; openSU defaults to on so the way back to Home stays visible).
    bool pinLibraryDock{true};

    /// How large the shelf's tiles are, 1 to 20 (iiSU `xmbIconSizeLevel`).
    int iconSize{defaultIconSize};

    /// The sort, the filter and the pages shown flat. The search text and the filter's hidden games
    /// are for one run and are not kept.
    library::ViewOptions view;

    /// The games the player hid.
    library::HiddenGames hidden;

    /// What the player put on Home or took off it.
    library::HomeChoices home;

    /// The folders the player made.
    library::PlayerFolders folders;

    /// The version the player made each game's default.
    library::VersionDefaults versionDefaults;

    /// Which game the player said a game they added is a port of.
    library::PortPicks portPicks;

    /// When each game was last launched from opensu.
    library::PlayHistory lastPlayed;

    /// How the home grid scrolls, when the player chose; else OPENSU_HOME_MODE (iiSU
    /// `singleScreenHomeDashboardMode`).
    std::optional<config::HomeMode> homeMode;

    /// Whether prompts draw A, B, X and Y by where they sit on the pad instead of their letters.
    bool facePositions{false};

    /// How the player is shown to Steam friends while openSU asks Steam for them
    /// (`library::fumarole::friends::showings`); empty for its first, invisible.
    std::string friendsShownAs;
    /// What a friend's new message shows, and whether nothing shows for now.
    MessageNoticesChoice messageNotices{MessageNoticesChoice::Off};
    bool doNotDisturb{false};
    /// The friends whose messages are never notified, by Steam id.
    std::vector<std::string> silencedFriends;

    /// How loud the interface's own sounds and menu music play, in percent; 0 is off.
    int interfaceVolume{maxInterfaceVolume};

    /// Built-in cores' games draw in the shell's window, the core still in its own process
    /// (`GameOverlay`'s `embedsGames`).
    bool embeddedRunner{false};
    /// What a visual preset needs that the player said no to downloading (`app::LookParts`), by
    /// download id: a launch asks for it no more.
    std::vector<std::string> declinedLookParts;
    /// Whether openSU looks for ROM folders when `romFolders` is empty; off once the player
    /// removed their last one, until they ask it to find them.
    bool findRomFolders{true};

    /// ROM roots the player set; the environment's, else the discovered ones, when empty.
    std::vector<std::filesystem::path> romFolders;
    /// Folders of games and shortcuts, read on every library reload; none until the player adds
    /// one.
    std::vector<std::filesystem::path> gameFolders;

    /// Steam install roots the player set; the environment's, else the discovered ones, when empty.
    std::vector<std::filesystem::path> steamRoots;

    /// Where games install.
    InstallFolders installFolders;

    /// The Wine binary Windows GOG and Epic games run under; the newest GE-Proton openSU
    /// keeps up to date when empty.
    std::filesystem::path wineRunner;
    /// Whether openSU checks for GE-Proton at start and daily, downloads the newest and
    /// removes all but the newest two; off, it checks only when asked and removes nothing.
    bool keepGeProtonCurrent{true};
    /// Whether Wii games on Dolphin play the real Wii Remotes when they are here; off, they always
    /// play the emulated remote on a pad.
    bool realWiiRemotes{true};
    /// The stick ring lights' colour by name (`app::RingLightSettings`' palette), "off", or empty
    /// to leave them as the system set them.
    std::string ringLightColour;
    /// The stick ring lights' brightness, in percent.
    int ringLightBrightness{100};
    /// Where the screen is in a Wii Remote's camera view, from pointing at its corners; the
    /// camera's whole view until then.
    std::optional<gamepad::WiiPointerRange> wiiPointer;
    /// Each calibrated pad's measured axes, by `gamepad::calibrationKey`.
    gamepad::PadCalibrations padCalibrations;
    /// The pads the player put in order, player 1 first.
    gamepad::PadOrder padOrder;
    /// How strongly a controller vibrates, in percent of what the game's setting gives, by
    /// `gamepad::calibrationKey`; one without vibrates fully.
    std::map<std::string, int> padVibration;
    /// The colour the player gave a controller (`ui::PadColour::key`), by the same key.
    std::map<std::string, std::string> padColours;
    /// The games pinned to a runner of their own, by game id: its Wine binary.
    std::map<std::string, std::filesystem::path> wineRunnerPins;
    /// The sink chosen for a screen, by `display::DrmScreen::identity`; a screen without one plays
    /// on its own sound output (`app::ScreenSound`).
    std::map<std::string, std::string> screenSinks;

    /// The games that run in a Wine prefix of their own instead of the shared one.
    library::wine::OwnPrefixes ownWinePrefixes;
    /// The games Play starts and a tile's Install takes the Windows build of, over this OS's own,
    /// by game id (`library::applyBuildPicks`).
    std::set<std::string> windowsBuilds;
    /// The games installed by Steam and by fumarole that run from fumarole's copy, by game id.
    std::set<std::string> throughFumarole;

    /// How large the interface is drawn, in percent (`minUiScale` to `maxUiScale`).
    int uiScale{defaultUiScale};
    /// The interface size set on a screen, by `display::DrmScreen::identity`; one without its own
    /// takes `uiScale`.
    std::map<std::string, int> screenUiScales;
    /// The resolution set on a screen in openSU's own session (`host::spelling`), by the same; one
    /// without its own is driven at the mode it starts with (`app::ScreenResolution`).
    std::map<std::string, std::string> screenModes;

    /// The HDMI input this machine is in on the TV on the network, from 1; 0 for the one the TV
    /// says (`display::hdmiPortOf`).
    int tvInput{0};
    /// openSU has the TV show this machine as it starts on the TV or moves to it.
    bool tvFollows{false};
    /// The volume buttons change the TV's volume while openSU shows on it.
    bool tvVolume{true};

    /// The on-screen keyboard openSU's fields open.
    input::KeyboardChoice keyboard;

    /// The night light in session mode.
    NightLightChoice nightLight{NightLightChoice::Desktop};

    /// The shell stands in portrait where the screen can be turned (`app::screen_orientation`).
    bool portrait{false};
    /// The machine does not sleep by itself; the screen still dims.
    bool keepAwake{false};
    /// Agents may drive openSU through its control channel and log in to this device from elsewhere
    /// (`app::AgentAccess`).
    bool agentAccess{true};
    /// The power profile last picked here, kept over a start and a change of charger; empty until
    /// one is.
    std::string powerProfile;
    /// The one for running on the battery; empty while it is the same.
    std::string powerProfileOnBattery;
    /// What Fixed limit and Adaptive hold to, and the battery's own while its profile is.
    PowerCeiling powerCeiling;
    PowerCeiling powerCeilingOnBattery;
    /// In session mode, the minutes without a touch until the screen turns off; 0 for never.
    int screenOffAfter{defaultScreenOffAfter};

    /// What the Quick settings panel holds; unset for its default layout.
    std::optional<QuickLayout> quickSettings;

    /// The browser's shortcuts, once the player changed them; else the default ones.
    std::optional<std::vector<BrowserShortcut>> browserShortcuts;
    [[nodiscard]] std::vector<BrowserShortcut> browserShortcutsNow() const {
        return browserShortcuts.value_or(defaultBrowserShortcuts());
    }

    /// The console art theme the home shows (`artwork::ConsoleThemes`); empty for the default.
    std::string consoleTheme;
    /// The interface theme the shell is drawn and sounds in (`theme::InterfaceThemes`); empty for
    /// the default.
    std::string interfaceTheme;
    /// Whether a theme with two sides shows its dark one; unset until the player chose a theme or
    /// a side, for the side the theme's id stands for (`theme::InterfaceThemes::choiceOf`).
    std::optional<bool> darkMode;
    /// The name other openSUs on the LAN list this one by; empty for the machine's host name.
    std::string lanName;
    /// Whether a game streamed from another openSU shows the stream's meter over its picture.
    bool streamMeter{true};
    /// Whether paired openSUs see this one's games and may play them from here.
    bool lanShareGames{true};
    /// Wi-Fi looks for no other networks while a game streams (`app::LinkKeeper`).
    bool steadyWifi{true};
    /// The root helper openSU last asked to install after a stream went without it.
    std::string rootHelperAsked;
    /// Play online also dials over the embedded ZeroTier node, which reaches ZeroTier's roots.
    bool onlineZeroTier{true};
    /// Whether the interface theme's menu music plays behind the menus.
    bool menuMusic{false};
    /// Whether the interface's ground and accent take the colours of the focused game's art, in a
    /// theme that lets them.
    bool gameColours{true};
    /// The style the player picked for a theme, by its id; a theme not here is in its own.
    std::map<std::string, config::InterfaceStyle> interfaceStyles;
    /// The one style a file from before kept for every theme: read, never written, and carried to
    /// the theme in use (`InterfaceThemeSettings`).
    std::optional<config::InterfaceStyle> formerStyle;
    /// How Split's list orders Library and the folders; its letters are by name.
    library::SortKey listSort{library::SortKey::Name};
    config::CoverBehind coverBehind{config::CoverBehind::Plain};
    /// A game's page is headed by its wide picture and logo, where it has the picture, in place of
    /// its cover.
    bool heroPages{false};
    /// Quick settings says the Wi-Fi signal in percent beside its icon.
    bool wifiPercent{false};
    /// The STUN servers Play online asks, `host:port` and comma-separated; empty for the default.
    std::string onlineStunServers;
    /// The Nostr relays public games are listed on, `wss://` URLs comma-separated; empty for
    /// Lucent's default relays (`online::LobbyPlaces`).
    std::string onlineLobbyRelays;
    /// A self-hosted lobby server's base URL, listing public games in place of the relays.
    std::string onlineLobbyServer;
    /// A file holding the ZeroTier root set Play online's node uses; empty for ZeroTier's own
    /// roots.
    std::filesystem::path onlineZeroTierRoots;
    std::filesystem::path saveShareFolder;
    /// The WebDAV folder's address and user.
    std::string saveShareUrl;
    std::string saveShareUser;
    /// Where saves are shared beside the LAN; its passphrase and WebDAV password are secrets.
    SaveShareKind saveShare{SaveShareKind::Off};
    /// Which interface sounds play, when the player chose: one of openSU's sets, or iiSU's
    /// from the file placed in the iiSU folder (`artwork::IisuInstall`); else the interface
    /// theme's.
    std::optional<SoundSet> interfaceSounds;

    /// The player's changes to the shortcut table.
    input::ShortcutOverrides shortcuts;

    /// The plugins the player turned on or off, by id. A bundled plugin not listed runs.
    std::map<std::string, PluginChoice> plugins;

    /// The integrations the player turned on; all off until they do.
    IntegrationChoices integrations;

    /// Adds `folder` to `romFolders` unless it is there already.
    void addRomFolder(const std::filesystem::path& folder);
    /// Takes `folder` out of `romFolders`; the last one gone, none is looked for.
    void removeRomFolder(const std::filesystem::path& folder);
    /// Whether any folder the settings keep is `folder`.
    [[nodiscard]] bool namesFolder(const std::filesystem::path& folder) const;
    /// Adds `folder` to `gameFolders` unless it is there already.
    void addGameFolder(const std::filesystem::path& folder);
    /// Takes `folder` out of `gameFolders`.
    void removeGameFolder(const std::filesystem::path& folder);

    bool operator==(const Settings&) const = default;
};

/// `base` with what the player set in `settings` in place of the environment's: the home mode and
/// the ROM and Steam roots.
[[nodiscard]] config::Config resolved(config::Config base, const Settings& settings);

/// The settings as their file writes them, on one line.
[[nodiscard]] std::string toText(const Settings& settings);

/// Sets the keys of the JSON object `changes` (a key set to null takes its default) as the file
/// would read them, with the shipped chords from `machineChordButton`. False with `error`, and
/// `settings` untouched, when it is not an object or a value is refused.
[[nodiscard]] bool patch(Settings& settings, std::string_view changes, std::string& error,
                         gamepad::Button machineChordButton = gamepad::Button::Guide);

class Store {
  public:
    /// `machineChordButton` is where this machine's shipped chords start (`input::Shortcuts`).
    explicit Store(std::filesystem::path file,
                   gamepad::Button machineChordButton = gamepad::Button::Guide);

    /// The saved settings. A file that is missing gives the defaults; one that cannot be read or
    /// parsed, or a value that is not one of the choices, is reported and takes the default.
    [[nodiscard]] Settings load() const;

    /// Replaces the file whole. False with `error` when it cannot; the old file is then kept.
    [[nodiscard]] bool save(const Settings& settings, std::string& error) const;

    [[nodiscard]] const std::filesystem::path& file() const noexcept {
        return file_;
    }

  private:
    std::filesystem::path file_;
    gamepad::Button machineChordButton_;
};

} // namespace opensu::settings
