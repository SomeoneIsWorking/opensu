#include "config.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <ranges>
#include <string_view>
#include <vector>

#include "clock/local_time.hpp"
#include "display/scale.hpp"
#include "install_layout.hpp"
#include "launch/process_id.hpp"
#include "locations.hpp"
#include "lucent/config.h"
#include "lucent/log.h"
#include "lucent/text.h"

namespace opensu::config {
namespace {

// Lucent's reader: the platform's own call (getenv is deprecated in the UCRT), read once.
std::string_view env(const char* name) {
    return lucent::config::text(name);
}

int envInt(const char* name, int fallback) {
    const std::string_view raw = env(name);
    if (raw.empty()) {
        return fallback;
    }
    int value = 0;
    const auto [end, error] = std::from_chars(raw.data(), raw.data() + raw.size(), value);
    if (error != std::errc{} || end != raw.data() + raw.size()) {
        lucent::warn("config", "{} is not a number; using {}", name, fallback);
        return fallback;
    }
    return value;
}

std::optional<float> envScale(const char* name) {
    const std::string_view raw = env(name);
    if (raw.empty()) {
        return std::nullopt;
    }
    float value = 0.0F;
    const auto [end, error] =
        lucent::text::from_chars_real(raw.data(), raw.data() + raw.size(), value);
    if (error != std::errc{} || end != raw.data() + raw.size() || value <= 0.0F) {
        lucent::warn("config", "{} is not pixels per dp; leaving the scale to the display", name);
        return std::nullopt;
    }
    return value;
}

std::uint16_t envPort(const char* name, std::uint16_t fallback) {
    const int value = envInt(name, fallback);
    if (value < 0 || value > 65535) {
        lucent::warn("config", "{} is out of range; using {}", name, fallback);
        return fallback;
    }
    return static_cast<std::uint16_t>(value);
}

bool envBool(const char* name, bool fallback) {
    const std::string_view raw = env(name);
    if (raw.empty()) {
        return fallback;
    }
    return raw == "1" || raw == "true" || raw == "yes";
}

std::optional<HomeMode> envHomeMode(const char* name) {
    const std::string_view raw = env(name);
    if (raw.empty()) {
        return std::nullopt;
    }
    if (const std::optional<HomeMode> mode = homeModeOf(raw)) {
        return mode;
    }
    lucent::warn("config",
                 "{} is not standard, pages, dense, list or covers; the interface theme's stands",
                 name);
    return std::nullopt;
}

std::optional<device::BatteryStatus> envBattery(const char* name) {
    const std::string_view raw = env(name);
    if (raw.empty()) {
        return std::nullopt;
    }
    const std::optional<device::BatteryStatus> status = batteryStandInOf(raw);
    if (!status) {
        lucent::warn("config", "{} is not 0 to 100, with ,charging or not; using the machine's",
                     name);
    }
    return status;
}

std::optional<device::WifiStatus> envWifi(const char* name) {
    const std::string_view raw = env(name);
    if (raw.empty()) {
        return std::nullopt;
    }
    const std::optional<device::WifiStatus> status = wifiStandInOf(raw);
    if (!status) {
        lucent::warn("config", "{} is not 0 to 100 or off; using the machine's", name);
    }
    return status;
}

/// Splits a path list on the platform's separator. A trailing or repeated separator is not
/// an error, so an empty element is simply dropped.
std::vector<std::filesystem::path> splitPaths(std::string_view raw) {
    std::vector<std::filesystem::path> out;
    std::size_t start = 0;
    while (start <= raw.size()) {
        const std::size_t end = raw.find(pathListSeparator, start);
        const std::size_t stop = end == std::string_view::npos ? raw.size() : end;
        if (stop > start) {
            out.emplace_back(raw.substr(start, stop - start));
        }
        if (end == std::string_view::npos) {
            break;
        }
        start = end + 1;
    }
    return out;
}

/// Reads "SYSTEM=program arg;SYSTEM2=program". Splitting on '=' and then on
/// whitespace keeps a command's own arguments unambiguous. A system name is
/// upper-cased, because a ROM's system is matched that way.
EmulatorCommands parseEmulators(std::string_view raw) {
    EmulatorCommands out;
    std::size_t start = 0;
    while (start <= raw.size()) {
        const std::size_t end = std::min(raw.find(';', start), raw.size());
        const std::string_view entry = raw.substr(start, end - start);
        if (!entry.empty()) {
            const std::size_t equals = entry.find('=');
            if (equals != std::string_view::npos) {
                std::string name{entry.substr(0, equals)};
                std::ranges::transform(name, name.begin(), [](unsigned char c) {
                    return static_cast<char>(std::tolower(c));
                });
                std::vector<std::string> words = splitWords(entry.substr(equals + 1));
                if (name.empty() || words.empty()) {
                    lucent::warn("config", "ignoring emulator entry without a system or program");
                } else {
                    out.emplace(std::move(name), std::move(words));
                }
            } else {
                lucent::warn("config", "ignoring emulator entry without '=': {}", entry);
            }
        }
        if (end == raw.size()) {
            break;
        }
        start = end + 1;
    }
    return out;
}

} // namespace

std::string_view key(HomeMode mode) noexcept {
    switch (mode) {
    case HomeMode::Standard:
        return "standard";
    case HomeMode::Pages:
        return "pages";
    case HomeMode::Dense:
        return "dense";
    case HomeMode::List:
        return "list";
    case HomeMode::Covers:
        return "covers";
    }
    return "standard";
}

std::optional<HomeMode> homeModeOf(std::string_view text) noexcept {
    for (const HomeMode mode : allHomeModes) {
        if (key(mode) == text) {
            return mode;
        }
    }
    return std::nullopt;
}

namespace {

/// The whole number 0 to 100 `text` spells, or nothing.
std::optional<int> percentOf(std::string_view text) {
    int percent = -1;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), percent);
    if (error != std::errc{} || end != text.data() + text.size() || percent < 0 || percent > 100) {
        return std::nullopt;
    }
    return percent;
}

} // namespace

std::optional<device::BatteryStatus> batteryStandInOf(std::string_view text) {
    const std::size_t comma = text.find(',');
    const std::string_view how =
        comma == std::string_view::npos ? std::string_view{} : text.substr(comma + 1);
    if (comma != std::string_view::npos && how != "charging" && how != "plugged") {
        return std::nullopt;
    }
    const std::optional<int> percent = percentOf(text.substr(0, comma));
    if (!percent) {
        return std::nullopt;
    }
    return device::BatteryStatus{*percent, how == "charging", !how.empty()};
}

std::optional<device::WifiStatus> wifiStandInOf(std::string_view text) {
    if (text == "off") {
        return device::WifiStatus{};
    }
    const std::optional<int> percent = percentOf(text);
    if (!percent) {
        return std::nullopt;
    }
    return device::WifiStatus{true, percent};
}

std::vector<ControllerStandIn> controllerStandInsOf(std::string_view text) {
    constexpr std::string_view own = "own:";
    constexpr std::string_view held = "held:";
    std::vector<ControllerStandIn> pads;
    while (!text.empty()) {
        std::string_view one = text.substr(0, text.find(';'));
        text.remove_prefix(std::min(one.size() + 1, text.size()));
        ControllerStandIn pad;
        pad.held = one.starts_with(held);
        if (pad.held) {
            one.remove_prefix(held.size());
        }
        pad.own = one.starts_with(own);
        if (pad.own) {
            one.remove_prefix(own.size());
        }
        const std::size_t level = one.rfind('=');
        pad.name = one.substr(0, level);
        if (level != std::string_view::npos) {
            pad.battery = batteryStandInOf(one.substr(level + 1));
        }
        if (!pad.name.empty()) {
            pads.push_back(std::move(pad));
        }
    }
    return pads;
}

namespace {

/// `relative` under the prefix above `executable`'s directory; empty when `executable` is.
std::filesystem::path inPrefixOf(const std::filesystem::path& executable, const char* relative) {
    if (executable.empty()) {
        return {};
    }
    return executable.parent_path().parent_path() / relative;
}

} // namespace

std::filesystem::path gamescopeBeside(const std::filesystem::path& executable) {
    return inPrefixOf(executable, OPENSU_GAMESCOPE_RELATIVE);
}

std::filesystem::path dbusProxyBeside(const std::filesystem::path& executable) {
    return inPrefixOf(executable, OPENSU_DBUS_PROXY_RELATIVE);
}

std::filesystem::path fumaroleBeside(const std::filesystem::path& executable) {
    return inPrefixOf(executable, OPENSU_FUMAROLE_RELATIVE);
}

std::filesystem::path helperBeside(const std::filesystem::path& executable, std::string_view name) {
    if (executable.empty()) {
        return {};
    }
    return executable.parent_path() / (std::string{name} + OPENSU_EXECUTABLE_SUFFIX);
}

std::filesystem::path librashaderBeside(const std::filesystem::path& executable) {
    return inPrefixOf(executable, OPENSU_LIBRASHADER_RELATIVE);
}

Config read() {
    Config value;
    // Windows sets USERPROFILE, not HOME.
    if (const std::string_view home = env("HOME"); !home.empty()) {
        value.home = std::filesystem::path{home};
    } else if (const std::string_view profile = env("USERPROFILE"); !profile.empty()) {
        value.home = std::filesystem::path{profile};
    }
    value.steamRoots = splitPaths(env("OPENSU_STEAM_ROOTS"));
    value.romRoots = splitPaths(env("OPENSU_ROM_ROOTS"));
    value.emulators = parseEmulators(env("OPENSU_EMULATORS"));
    const InstallLayout layout = installLayout(env("OPENSU_ASSETS"));
    value.assetsDir = layout.assetsDir;
    value.executable = layout.executable;
    const std::string_view appImage = env("APPIMAGE");
    value.program = appImage.empty() ? value.executable : std::filesystem::path{appImage};
    value.gamescope = layout.gamescope;
    value.dbusProxy = layout.dbusProxy;
    value.retroRunner = layout.retroRunner;
    value.fumarole = layout.fumarole;
    value.browser = layout.browser;
    value.librashader = layout.librashader;
    const auto base = [&value](const char* variable, const char* fallback) {
        const std::string_view set = env(variable);
        return set.empty() ? value.home / fallback : std::filesystem::path{set};
    };
    value.xdgCacheHome = base("XDG_CACHE_HOME", ".cache");
    value.xdgDataHome = base("XDG_DATA_HOME", ".local/share");
    value.xdgConfigHome = base("XDG_CONFIG_HOME", ".config");
    value.xdgStateHome = base("XDG_STATE_HOME", ".local/state");
    if (const std::filesystem::path set{env("XDG_CONFIG_HOME")}; set.is_absolute()) {
        value.sessionXdgConfigHome = set;
    }
    const lucent::platform::Environment platformEnvironment{
        .home = env("HOME"),
        .xdg_config_home = env("XDG_CONFIG_HOME"),
        .appdata = env("APPDATA"),
        .xdg_data_home = env("XDG_DATA_HOME"),
        .xdg_cache_home = env("XDG_CACHE_HOME"),
        .xdg_runtime_dir = env("XDG_RUNTIME_DIR"),
        .local_appdata = env("LOCALAPPDATA"),
        .tmpdir = env("TMPDIR"),
        .xdg_state_home = env("XDG_STATE_HOME"),
    };
    const Locations locations = Locations::resolve(platformEnvironment);
    value.formerLocations = Locations::resolveFormer(platformEnvironment);
    // fumarole's own variable first, as it reads it.
    value.fumaroleDataDir =
        !env("FUMAROLE_DATA_DIR").empty()
            ? std::filesystem::path{env("FUMAROLE_DATA_DIR")}
            : lucent::platform::resolve_data_directory("fumarole", platformEnvironment)
                  .value_or(std::filesystem::path{});
    value.cacheDir = locations.cacheDir;
    value.dataDir = locations.dataDir;
    value.configDir = locations.configDir;
    value.runtimeDir = locations.runtimeDir;
    value.stateDir = locations.stateDir;
    value.logFile = value.stateDir / "opensu.log";
    if (constexpr std::string_view folder{OPENSU_USER_APPLICATIONS};
        !folder.empty() && !value.home.empty()) {
        value.applicationsDir = value.home / folder;
    }
    value.savesDir = value.dataDir / "saves";
    value.retroSystemDir = value.dataDir / "system";
    if (const std::string_view legendary = env("LEGENDARY_CONFIG_PATH"); !legendary.empty()) {
        value.legendaryConfigDir = std::filesystem::path{legendary};
    } else {
        value.legendaryConfigDir = value.configDir.parent_path() / "legendary";
    }
    value.homeMode = envHomeMode("OPENSU_HOME_MODE");
    value.clock24Hour = clock::localeClock24Hour();
    value.width = envInt("OPENSU_WIDTH", value.width);
    value.height = envInt("OPENSU_HEIGHT", value.height);
    value.displayScale = envScale(display::scaleVariable);
    value.television = envBool("OPENSU_TELEVISION", value.television);
    value.controlPort = envPort("OPENSU_CONTROL_PORT", value.controlPort);
    value.lanPort = envPort("OPENSU_LAN_PORT", value.lanPort);
    value.controlChannel = envBool("OPENSU_CONTROL_CHANNEL", value.controlChannel);
    value.namesSink = !env("PULSE_SINK").empty() || !env("PIPEWIRE_NODE").empty();
    value.gamescopeWaylandDisplay = std::string{env("GAMESCOPE_WAYLAND_DISPLAY")};
    value.insideGamescope = !value.gamescopeWaylandDisplay.empty();
    if (!value.insideGamescope) {
        value.desktopWaylandDisplay = std::string{env("WAYLAND_DISPLAY")};
    }
    value.currentDesktop = std::string{env("XDG_CURRENT_DESKTOP")};
    value.x11Display = std::string{env("DISPLAY")};
    value.eiSocket = std::string{env("LIBEI_SOCKET")};
    value.session = std::string{env("OPENSU_SESSION")};
    value.sessionInherited = !value.session.empty();
    if (value.session.empty()) {
        value.session = std::string{launch::sessionFamily} + std::to_string(launch::ownProcessId());
    }
    value.sessionBus = std::string{env("DBUS_SESSION_BUS_ADDRESS")};
    if (value.sessionBus.empty()) {
        value.sessionBus = "unix:path=" + (value.runtimeDir.parent_path() / "bus").string();
    }
    value.xdgDataDirs = {value.xdgDataHome};
    const std::string dataDirs{env("XDG_DATA_DIRS")};
    for (std::filesystem::path& dir :
         splitPaths(dataDirs.empty() ? "/usr/local/share:/usr/share" : dataDirs)) {
        value.xdgDataDirs.push_back(std::move(dir));
    }
    if (const std::string_view asked = env("OPENSU_FILE_REQUESTS"); asked == "session") {
        value.testedFileRequests = Config::TestedFileRequests::Session;
    } else if (asked == "desktop") {
        value.testedFileRequests = Config::TestedFileRequests::Desktop;
    }
    value.desktopRequest = value.runtimeDir / "desktop";
    value.gameOutputDir = value.runtimeDir / "games";
    value.retroControl = std::filesystem::path{env("OPENSU_RETRO_CONTROL")};
    value.achievementsUser = std::string{env("OPENSU_ACHIEVEMENTS_USER")};
    value.achievementsToken = std::string{env("OPENSU_ACHIEVEMENTS_TOKEN")};
    value.achievementsServer = std::string{env("OPENSU_ACHIEVEMENTS_SERVER")};
    value.executablePath = splitPaths(env("PATH"));
    std::error_code absent;
    if (std::filesystem::path own = fumaroleBeside(value.executable);
        std::filesystem::is_directory(own, absent)) {
        value.executablePath.insert(value.executablePath.begin(), std::move(own));
    }
    std::vector<std::filesystem::path> userBins{value.home / ".local/bin"};
#ifdef __APPLE__
    userBins.emplace_back("/opt/homebrew/bin");
    userBins.emplace_back("/usr/local/bin");
#endif
    for (std::filesystem::path& bin : userBins) {
        if (std::ranges::find(value.executablePath, bin) == value.executablePath.end()) {
            value.executablePath.push_back(std::move(bin));
        }
    }
    value.steamGridDbApi = std::string{env("OPENSU_STEAMGRIDDB_API")};
    value.releaseApi = std::string{env("OPENSU_RELEASE_API")};
    value.emulatorSources = std::string{env("OPENSU_EMULATOR_SOURCES")};
    value.themesRepository = std::string{env("OPENSU_THEMES")};
    value.themesKey = std::string{env("OPENSU_THEMES_KEY")};
    value.pluginsRepository = std::string{env("OPENSU_PLUGINS")};
    value.pluginsKey = std::string{env("OPENSU_PLUGINS_KEY")};
    value.libretroThumbnails = std::string{env("OPENSU_LIBRETRO_THUMBNAILS")};
    value.steamStandIn = std::string{env("OPENSU_STEAM_STAND_IN")};
    value.geProtonRelease = std::string{env("OPENSU_GE_PROTON_RELEASE")};
    value.batteryStandIn = envBattery("OPENSU_BATTERY");
    value.wifiStandIn = envWifi("OPENSU_WIFI");
    value.controllerStandIns = controllerStandInsOf(env("OPENSU_CONTROLLERS"));
    value.keyring = env("OPENSU_SECRET_STORE") != "file";
    for (const char* name : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
        if (const std::string_view locale = env(name); !locale.empty()) {
            value.messageLocale = std::string{locale};
            break;
        }
    }
    value.rootStepStandIn = std::filesystem::path{env("OPENSU_ROOT_STEP")};
    value.sessionRootStandIn = std::filesystem::path{env("OPENSU_SESSION_ROOT")};
    value.ledsStandIn = std::filesystem::path{env("OPENSU_LEDS")};
    value.polkitHelperStandIn = std::filesystem::path{env("OPENSU_POLKIT_HELPER")};
    return value;
}

std::vector<std::string> splitWords(std::string_view text) {
    std::vector<std::string> out;
    std::string current;
    char quote = '\0';
    for (const char c : text) {
        if (quote != '\0') {
            if (c == quote) {
                quote = '\0';
            } else {
                current.push_back(c);
            }
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            continue;
        }
        if (c == ' ' || c == '\t') {
            if (!current.empty()) {
                out.push_back(current);
                current.clear();
            }
            continue;
        }
        current.push_back(c);
    }
    if (!current.empty()) {
        out.push_back(current);
    }
    return out;
}

std::string shownPath(const std::filesystem::path& path, const std::filesystem::path& home) {
    std::string text = path.string();
    const std::string root = home.string();
    if (!root.empty() && text.starts_with(root + "/")) {
        return "~" + text.substr(root.size());
    }
    return text;
}

} // namespace opensu::config