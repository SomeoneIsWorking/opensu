// config — the one owner of the process environment.
//
// Every other module takes what it needs from Config instead of calling
// getenv, so the environment is read once, at startup, and the result is an
// immutable value that cannot drift under a subsystem that reads it later.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "device/battery.hpp"
#include "device/wifi.hpp"
#include "locations.hpp"

namespace opensu::config {

/// The separator of a list of paths in the environment (PATH): `;` where `:` is in a path (a
/// drive).
inline constexpr char pathListSeparator =
    std::filesystem::path::preferred_separator == '\\' ? ';' : ':';

/// The size `Config::logFile` reaches before it becomes `opensu.log.1` and starts again.
inline constexpr std::uint64_t logFileBytes = std::uint64_t{32} * 1024 * 1024;

/// How Home lays out its tiles: iiSU's two single-screen dashboard modes (iiSU fs7), then
/// openSU's own.
enum class HomeMode : std::uint8_t {
    /// One horizontal grid that scrolls continuously (iiSU ap6 Flow); iiSU's default.
    Standard,
    /// Horizontal pages with neighbour peeks and page dots (iiSU ap6 Paged).
    Pages,
    /// Standard's strip with small tiles in as many rows as fill the screen.
    Dense,
    /// A column of rows, the focused game's details beside it.
    List,
    /// Dense's strip with tiles as tall as a box's cover.
    Covers,
};

inline constexpr std::array allHomeModes{HomeMode::Standard, HomeMode::Pages, HomeMode::Dense,
                                         HomeMode::List, HomeMode::Covers};

/// The mode's spelling in OPENSU_HOME_MODE and the settings file: `standard`, `pages`, `dense`,
/// `list` or `covers`.
[[nodiscard]] std::string_view key(HomeMode mode) noexcept;
/// The mode spelled `text`, or nothing for another spelling.
[[nodiscard]] std::optional<HomeMode> homeModeOf(std::string_view text) noexcept;

/// The level `text` spells for OPENSU_BATTERY, `65`, `65,charging` or `65,plugged`, or nothing for
/// another spelling.
[[nodiscard]] std::optional<device::BatteryStatus> batteryStandInOf(std::string_view text);

/// The state `text` spells for OPENSU_WIFI, a signal of 0 to 100 or `off`, or nothing for another
/// spelling.
[[nodiscard]] std::optional<device::WifiStatus> wifiStandInOf(std::string_view text);

/// A controller a test run shows as connected.
struct ControllerStandIn {
    std::string name;
    /// A handheld's own controls.
    bool own{false};
    std::optional<device::BatteryStatus> battery;
    /// Whether A is held on it.
    bool held{false};
};

/// The controllers `text` spells for OPENSU_CONTROLLERS, in player order: names split by `;`, each
/// with `=65` or `=65,charging` for a battery, `own:` before a handheld's own controls and
/// `held:` before one with A held.
[[nodiscard]] std::vector<ControllerStandIn> controllerStandInsOf(std::string_view text);

/// Emulator commands per system, as "SYSTEM=program|arg|arg".
using EmulatorCommands = std::map<std::string, std::vector<std::string>, std::less<>>;

/// The whole environment, resolved once.
/// A shell-like command's words; single or double quotes let a word hold spaces.
[[nodiscard]] std::vector<std::string> splitWords(std::string_view text);

/// `path` as the player reads it: under `home`, written from `~`.
[[nodiscard]] std::string shownPath(const std::filesystem::path& path,
                                    const std::filesystem::path& home);

struct Config {
    /// The user's home directory ($HOME, else Windows' %USERPROFILE%). Every store keeps its data
    /// under it, so this is resolved rather than guessed by every library source.
    std::filesystem::path home;

    /// Explicit Steam install roots; discovered when empty.
    std::vector<std::filesystem::path> steamRoots;

    /// ROM roots, each holding one folder per system; discovered when empty.
    std::vector<std::filesystem::path> romRoots;

    /// The player's games folders (`library::folder::scan`).
    std::vector<std::filesystem::path> gameFolders;

    /// Per-system emulator commands, keyed by system ("ps2"), overriding the ones found.
    EmulatorCommands emulators;

    /// Where the shipped typeface lives: `OPENSU_ASSETS`, else `share/opensu` beside the
    /// executable's directory, as installed and as staged in the build tree.
    std::filesystem::path assetsDir;

    /// openSU's executable, in the directory this process runs from (`SDL_GetBasePath`);
    /// empty when SDL cannot tell.
    std::filesystem::path executable;

    /// What starts this openSU from outside it, as a session entry does: the AppImage it runs
    /// from (APPIMAGE, set by the AppImage runtime), else `executable`.
    std::filesystem::path program;

    /// The Gamescope fork the stage and the login session run, next to this executable's prefix;
    /// see `gamescopeBeside`. May not exist when opensu was built without the fork.
    std::filesystem::path gamescope;

    /// The xdg-dbus-proxy fork Isolated Steam's filtered bus runs; see `dbusProxyBeside`.
    std::filesystem::path dbusProxy;

    /// The libretro runner built-in emulators start; see `InstallLayout::retroRunner`.
    std::filesystem::path retroRunner;

    /// openSU's own fumarole where it has a fixed place; see `InstallLayout::fumarole`.
    std::filesystem::path fumarole;

    /// openSU's browser (`opensu-browser`); empty where there is none.
    std::filesystem::path browser;

    /// The librashader the runner loads for a shader preset; see `librashaderBeside`. Missing when
    /// openSU was built without it.
    std::filesystem::path librashader;

    /// The XDG base directories, each `$XDG_<NAME>_HOME` or its default under `home`. Plugins
    /// name their read paths relative to these (`{xdg_cache}` and so on).
    std::filesystem::path xdgCacheHome;
    std::filesystem::path xdgDataHome;
    /// fumarole's data folder, by the rule fumarole itself resolves it with (Lucent's data
    /// directory: XDG on Linux, Application Support on macOS; `FUMAROLE_DATA_DIR` before it, which
    /// the Activity sets on Android); empty when it cannot be resolved.
    std::filesystem::path fumaroleDataDir;
    std::filesystem::path xdgConfigHome;
    std::filesystem::path xdgStateHome;
    /// `$XDG_CONFIG_HOME` as the session sets it, which every game openSU starts inherits;
    /// empty when it is unset or not absolute.
    std::filesystem::path sessionXdgConfigHome;

    /// openSU's logs and the state a run leaves that is no setting, the session's Gamescope
    /// logs among it (`Locations`): `$XDG_STATE_HOME/opensu` on Linux, `~/Library/Logs/openSU
    /// ` on macOS, `%LOCALAPPDATA%/OpenSU/state` on Windows, the app's files directory on
    /// Android.
    std::filesystem::path stateDir;

    /// openSU's log when it has no stderr (a Windows GUI program started without a console, a
    /// macOS app opened from Finder) and `LUCENT_LOG_FILE` names none:
    /// `<stateDir>/opensu.log`, bounded by `logFileBytes`.
    std::filesystem::path logFile;

    /// openSU's cache, downloaded artwork among it (`Locations`):
    /// `$XDG_CACHE_HOME/opensu`, else
    /// `~/.cache/opensu`, on Linux.
    std::filesystem::path cacheDir;

    /// openSU's own data, the store sign-ins among it (`Locations`):
    /// `$XDG_DATA_HOME/opensu`, else
    /// `~/.local/share/opensu`, on Linux.
    std::filesystem::path dataDir;

    /// Where the player's own apps are kept, which Add to Applications writes to: `~/Applications`
    /// on macOS; empty elsewhere.
    std::filesystem::path applicationsDir;

    /// openSU's settings, which the player's choices are saved in (`Locations`):
    /// `$XDG_CONFIG_HOME/opensu`, else `~/.config/opensu`, on Linux.
    std::filesystem::path configDir;

    /// Save RAM of games the built-in libretro runner plays, one folder per system:
    /// `<dataDir>/saves`.
    std::filesystem::path savesDir;

    /// The files libretro cores look up by name, BIOS images among them: `<dataDir>/system`.
    std::filesystem::path retroSystemDir;

    /// The home grid's dashboard mode, from OPENSU_HOME_MODE (`standard` or `pages`); none
    /// leaves it to the player's choice and then the interface theme.
    std::optional<HomeMode> homeMode;

    /// Whether the clock reads 24-hour time, from the LC_TIME locale's time format.
    bool clock24Hour{true};
    /// Whether empty `romRoots` are discovered; else there are none.
    bool findRomRoots{true};

    /// Window size: dp for the shell's window on a display, pixels for a hidden one and the
    /// runner's.
    int width{1280};
    int height{800};
    /// Pixels per dp stated in OPENSU_DISPLAY_SCALE (`display::scaleVariable`); none leaves
    /// the scale to `display::DisplayScale`.
    std::optional<float> displayScale;
    /// OPENSU_TELEVISION: the screen is taken for a television's, whatever SDL calls it.
    bool television{false};

    /// The loopback control channel's port. Zero asks the system for a free one.
    std::uint16_t controlPort{7311};
    /// The port other openSUs on the LAN reach this one on while LAN is on. Zero asks the
    /// system for a free one, which the announcement carries.
    std::uint16_t lanPort{7312};

    /// Whether the control channel runs at all. It is on by default because it
    /// is how an automated run drives the shell, and it listens on loopback
    /// only; the environment can move it, never close it.
    bool controlChannel{true};

    /// Whether the environment names the sink sound goes to (PULSE_SINK, PIPEWIRE_NODE), as a
    /// tool does for a hidden run whose sound it listens to.
    bool namesSink{false};

    /// Whether opensu itself runs inside a Gamescope; when not, it starts one.
    bool insideGamescope{false};

    /// The X display openSU's window is on (DISPLAY): inside Gamescope, its Xwayland.
    std::string x11Display;

    /// The libei socket of the Gamescope openSU runs in (LIBEI_SOCKET), where a remote
    /// player's pointer is made; empty outside one.
    std::string eiSocket;

    /// The desktop's Wayland socket, where its display settings are reached: WAYLAND_DISPLAY
    /// outside Gamescope; empty in openSU's own session.
    std::string desktopWaylandDisplay;

    /// The desktop openSU runs on, XDG_CURRENT_DESKTOP ("KDE", "ubuntu:GNOME"); empty when none
    /// says.
    std::string currentDesktop;

    /// Gamescope's own Wayland socket under XDG_RUNTIME_DIR (GAMESCOPE_WAYLAND_DISPLAY), for the
    /// games it shows; empty outside Gamescope.
    std::string gamescopeWaylandDisplay;

    /// Names every scope opensu creates, `<session>-<role>[-N].scope`. From
    /// OPENSU_SESSION, which the login session sets for the opensu inside it;
    /// otherwise `opensu-<pid>`.
    std::string session;

    /// Whether OPENSU_SESSION was set, which means a session already wraps this process.
    bool sessionInherited{false};

    /// legendary's configuration, as legendary finds it: `LEGENDARY_CONFIG_PATH`, else
    /// `$XDG_CONFIG_HOME/legendary`, else `~/.config/legendary`.
    std::filesystem::path legendaryConfigDir;

    /// openSU's per-login files (`Locations`): `$XDG_RUNTIME_DIR/opensu`, else
    /// `/run/user/<uid>/opensu`, on Linux.
    std::filesystem::path runtimeDir;

    /// Where an install under the project's former name kept the same five directories
    /// (`Locations::resolveFormer`); the shell moves them in at start (`Locations::adopt`).
    std::optional<Locations> formerLocations;

    /// The five directories above, as `Locations`.
    [[nodiscard]] Locations locations() const {
        return Locations{.configDir = configDir,
                         .dataDir = dataDir,
                         .cacheDir = cacheDir,
                         .runtimeDir = runtimeDir,
                         .stateDir = stateDir};
    }

    /// The desktop's session bus: DBUS_SESSION_BUS_ADDRESS, else `unix:path=<XDG_RUNTIME_DIR>/bus`.
    std::string sessionBus;

    /// The folders of the system's shared data, most important first: XDG_DATA_HOME, then
    /// XDG_DATA_DIRS or its default.
    std::vector<std::filesystem::path> xdgDataDirs;

    /// OPENSU_FILE_REQUESTS: a hidden run answers what programs ask for over the session bus, as
    /// openSU does in its own session (`session`) or on a desktop (`desktop`).
    enum class TestedFileRequests : std::uint8_t { None, Session, Desktop };
    TestedFileRequests testedFileRequests{TestedFileRequests::None};

    /// The note a login session's Switch to desktop leaves: `<runtimeDir>/desktop`.
    std::filesystem::path desktopRequest;

    /// Where a launched game's stdout and stderr go, one log per launch, where the launcher keeps
    /// none of its own (`ProcessLauncher::keepsOutput`): `<runtimeDir>/games`.
    std::filesystem::path gameOutputDir;

    /// Where `opensu-retro` announces its control port or its load failure, from
    /// OPENSU_RETRO_CONTROL, which the shell sets for each launch; empty when unset.
    std::filesystem::path retroControl;
    /// The player's RetroAchievements account for a launch of `opensu-retro`, from
    /// OPENSU_ACHIEVEMENTS_USER and OPENSU_ACHIEVEMENTS_TOKEN, which the shell sets; empty when
    /// unset.
    std::string achievementsUser;
    std::string achievementsToken;
    /// Another server in place of RetroAchievements' own (OPENSU_ACHIEVEMENTS_SERVER), for tests;
    /// empty for its own.
    std::string achievementsServer;

    /// The directories searched for a launch's program: the package's own fumarole's
    /// (`fumaroleBeside`), which matches this openSU, PATH, then the user's `~/.local/bin` (and
    /// Homebrew's on macOS) when PATH lacks them, as a desktop-started app's PATH does.
    std::vector<std::filesystem::path> executablePath;

    /// libretro-thumbnails' root, from OPENSU_LIBRETRO_THUMBNAILS, which points a test run at
    /// a stand-in; empty for the real one.
    std::string libretroThumbnails;
    /// A stand-in for Steam's store, CDN and `GetItems`, from OPENSU_STEAM_STAND_IN; empty for
    /// Steam's own.
    std::string steamStandIn;

    /// SteamGridDB's API root, from OPENSU_STEAMGRIDDB_API, which points a test run at a
    /// stand-in; empty for SteamGridDB's own.
    std::string steamGridDbApi;

    /// openSU's own latest release as GitHub release JSON, from OPENSU_RELEASE_API, which points a
    /// test run at a stand-in whose packages are downloaded from its own origin; empty for
    /// openSU's releases on GitHub.
    std::string releaseApi;

    /// The emulators' release sources (`library::roms::SourceFeed`), from OPENSU_EMULATOR_SOURCES,
    /// which points a test run at a stand-in; empty for openSU's repository.
    std::string emulatorSources;

    /// The interface themes' repository (`theme::themesRepository`), from OPENSU_THEMES, which
    /// points a test run at a stand-in; empty for openSU's own. Its index is signed with the key
    /// whose public half OPENSU_THEMES_KEY has in hex, openSU's when unset.
    std::string themesRepository;
    std::string themesKey;
    /// The same of the plugins' repository (`plugin::pluginsRepository`), from OPENSU_PLUGINS and
    /// OPENSU_PLUGINS_KEY.
    std::string pluginsRepository;
    std::string pluginsKey;

    /// The level a test run shows as the system battery, from OPENSU_BATTERY; nothing for the
    /// machine's own.
    std::optional<device::BatteryStatus> batteryStandIn;
    /// The Wi-Fi a test run shows, from OPENSU_WIFI; nothing for the machine's own.
    std::optional<device::WifiStatus> wifiStandIn;
    /// The controllers a test run shows, from OPENSU_CONTROLLERS; empty for the machine's own.
    std::vector<ControllerStandIn> controllerStandIns;

    /// The GE-Proton release openSU installs, as GitHub release JSON, from
    /// OPENSU_GE_PROTON_RELEASE (a test run names an older release by tag); empty for the
    /// latest.
    std::string geProtonRelease;

    /// The language polkit words its questions in: LC_ALL, else LC_MESSAGES, else LANG, else C.
    std::string messageLocale{"C"};

    /// What the session install runs through pkexec in place of its installer, from
    /// OPENSU_ROOT_STEP, so a test run asks polkit for the password and installs nothing;
    /// empty for the installer.
    std::filesystem::path rootStepStandIn;

    /// A folder standing in for `/` where session mode looks for its entry and selector, from
    /// OPENSU_SESSION_ROOT, so a test run sees session mode as that folder has it, whatever
    /// this machine has installed; empty for `/`.
    std::filesystem::path sessionRootStandIn;

    /// A folder standing in for `/sys/class/leds` where the stick lights are looked for, from
    /// OPENSU_LEDS, so a test run sees a handheld's lights; empty for `/sys/class/leds`.
    std::filesystem::path ledsStandIn;

    /// What openSU's polkit agent runs in place of polkit-agent-helper-1, from
    /// OPENSU_POLKIT_HELPER, so a test run scripts PAM's side; empty for the installed helper.
    std::filesystem::path polkitHelperStandIn;

    /// Whether secrets go to the desktop's keyring; OPENSU_SECRET_STORE=file keeps them in an
    /// owner-only file under the config dir instead.
    bool keyring{true};
};

/// Where the Gamescope fork sits for a opensu at `executable`:
/// `<prefix>/libexec/opensu/gamescope` for `<prefix>/bin/opensu` as installed, and
/// `<build>/libexec/opensu/gamescope` for
/// `<build>/src/opensu` in the build tree. Empty when `executable` is empty.
[[nodiscard]] std::filesystem::path gamescopeBeside(const std::filesystem::path& executable);

/// Where the xdg-dbus-proxy fork sits for a opensu at `executable`:
/// `<prefix>/libexec/opensu/xdg-dbus-proxy`, as `gamescopeBeside`. Empty when `executable` is.
[[nodiscard]] std::filesystem::path dbusProxyBeside(const std::filesystem::path& executable);

/// The folder of the fumarole a package of openSU carries, for a opensu at `executable`:
/// `<prefix>/libexec/opensu/fumarole`. Only packages have one. Empty when `executable` is.
[[nodiscard]] std::filesystem::path fumaroleBeside(const std::filesystem::path& executable);

/// Where openSU's helper program `name` (`opensu-retro`, `opensu-browser`) sits for a
/// opensu at `executable`: in the same directory, `.exe` on Windows. Empty when `executable` is
/// empty.
[[nodiscard]] std::filesystem::path helperBeside(const std::filesystem::path& executable,
                                                 std::string_view name);

/// Where librashader sits for an executable at `executable`:
/// `<prefix>/<libdir>/opensu/librashader.so` for `<prefix>/bin/opensu-retro`, and
/// `<build>/<libdir>/opensu/librashader.so` in the build tree. Empty when `executable` is
/// empty.
[[nodiscard]] std::filesystem::path librashaderBeside(const std::filesystem::path& executable);

/// Reads the environment into a configuration. Values that cannot be parsed fall back to the
/// default and are reported. `main` reads it once and hands the value to whoever needs it.
[[nodiscard]] Config read();

} // namespace opensu::config