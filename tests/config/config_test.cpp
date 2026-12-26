// Values read from the environment. ctest sets or unsets the variable per test;
// the argument says which to expect.
#include "clock/local_time.hpp"
#include "config/config.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include <unistd.h>

#include "support/test_main.hpp"

namespace {

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

} // namespace

int main(int argc, char** argv) try {
    expect(argc == 2, "one argument naming the case");
    const opensu::config::Config& config = opensu::config::read();
    const std::string which{argv[1]};
    using opensu::clock::timeFormatIs24Hour;
    if (which == "time-format") {
        expect(timeFormatIs24Hour("%H:%M:%S"), "the C locale is 24-hour");
        expect(timeFormatIs24Hour("%T"), "%T is 24-hour");
        expect(!timeFormatIs24Hour("%r"), "en_US's %r is 12-hour");
        expect(!timeFormatIs24Hour("%I:%M:%S %p"), "%I is 12-hour");
        expect(!timeFormatIs24Hour("%l:%M %p"), "%l is 12-hour");
        expect(timeFormatIs24Hour("%%I %H"), "an escaped percent is not a directive");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "display-scale") {
        expect(config.displayScale == 2.625F, "OPENSU_DISPLAY_SCALE is read");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "display-scale-default") {
        expect(!config.displayScale, "no scale is stated unless told");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "television") {
        expect(config.television, "OPENSU_TELEVISION is read");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "wifi-stand-in") {
        using opensu::config::wifiStandInOf;
        expect(config.wifiStandIn && config.wifiStandIn->connected &&
                   config.wifiStandIn->percent == 62,
               "OPENSU_WIFI is read");
        const auto off = wifiStandInOf("off");
        expect(off && !off->connected && !off->percent, "off is Wi-Fi not connected");
        expect(!wifiStandInOf("101") && !wifiStandInOf("") && !wifiStandInOf("on"),
               "other spellings");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "battery-stand-in") {
        using opensu::config::batteryStandInOf;
        expect(config.batteryStandIn && config.batteryStandIn->percent == 37 &&
                   config.batteryStandIn->charging,
               "OPENSU_BATTERY is read");
        const auto plain = batteryStandInOf("65");
        expect(plain && plain->percent == 65 && !plain->charging, "a bare level discharges");
        expect(batteryStandInOf("0").has_value() && batteryStandInOf("100").has_value(),
               "the ends");
        expect(!batteryStandInOf("101") && !batteryStandInOf("-1"), "out of range");
        expect(!batteryStandInOf("") && !batteryStandInOf(",charging") &&
                   !batteryStandInOf("65,full"),
               "other spellings");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "gamescope") {
        using opensu::config::gamescopeBeside;
        const std::filesystem::path rel{OPENSU_GAMESCOPE_RELATIVE};
        expect(gamescopeBeside("/prefix/bin/opensu") == "/prefix" / rel,
               "an installed opensu finds the fork under its prefix");
        expect(gamescopeBeside("/build/src/opensu") == "/build" / rel,
               "a build-tree opensu finds the staged fork under the build directory");
        expect(gamescopeBeside("").empty(), "an unknown executable has no fork");
        expect(opensu::config::dbusProxyBeside("/prefix/bin/opensu") ==
                   "/prefix" / std::filesystem::path{OPENSU_DBUS_PROXY_RELATIVE},
               "an installed opensu finds the proxy fork under its prefix");
        expect(opensu::config::fumaroleBeside("/prefix/bin/opensu") ==
                   "/prefix" / std::filesystem::path{OPENSU_FUMAROLE_RELATIVE},
               "a package's own fumarole sits under its prefix");
        expect(config.dbusProxy.filename() == "xdg-dbus-proxy", "the config names the proxy");
        expect(config.gamescope.filename() == "gamescope", "the config names the fork binary");
        expect(opensu::config::helperBeside("/prefix/bin/opensu", "opensu-retro") ==
                       std::filesystem::path{"/prefix/bin"} /
                           (std::string{"opensu-retro"} + OPENSU_EXECUTABLE_SUFFIX) &&
                   opensu::config::helperBeside("", "opensu-retro").empty(),
               "the libretro runner sits beside opensu");
        expect(config.retroRunner.stem() == "opensu-retro", "the config names the runner");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "runtime") {
        expect(config.runtimeDir == "/xdg-runtime/opensu",
               "XDG_RUNTIME_DIR holds " OPENSU_DISPLAY_NAME "'s files");
        expect(config.desktopRequest == "/xdg-runtime/opensu/desktop",
               "the desktop request is a runtime file");
        expect(config.gameOutputDir == "/xdg-runtime/opensu/games",
               "launched games' output is kept under the runtime directory");
        expect(config.retroControl == "/xdg-runtime/opensu/retro-1.json",
               "OPENSU_RETRO_CONTROL names the runner's control file");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "paths") {
        using Paths = std::vector<std::filesystem::path>;
        expect(config.romRoots == Paths{"/roms/a", "/roms/b"},
               "OPENSU_ROM_ROOTS splits on ':', dropping empty entries");
        expect(config.executablePath.size() >= 3 &&
                   Paths(config.executablePath.begin(), config.executablePath.begin() + 3) ==
                       Paths{"/bin-a", "/bin-b", config.home / ".local/bin"},
               "PATH splits on ':', then the user's own bin folder a desktop launch leaves out");
        expect(config.logFile == config.stateDir / "opensu.log", "the log file is a state file");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "state-dir") {
        expect(config.stateDir == "/xdg-state/opensu",
               "XDG_STATE_HOME holds " OPENSU_DISPLAY_NAME "'s logs");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "runtime-default") {
        expect(config.runtimeDir == "/run/user/" + std::to_string(getuid()) + "/opensu",
               "without XDG_RUNTIME_DIR, the user's /run/user folder");
        expect(config.retroControl.empty(), "no control file outside a launch");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "library-dirs") {
        const std::filesystem::path support = config.home / "Library" / "Application Support";
        expect(config.configDir == support / OPENSU_DISPLAY_NAME &&
                   config.dataDir == support / OPENSU_DISPLAY_NAME,
               "settings and data are in Application Support");
        expect(config.savesDir == support / OPENSU_DISPLAY_NAME / "saves",
               "save RAM sits in " OPENSU_DISPLAY_NAME "'s data");
        expect(config.cacheDir == config.home / "Library" / "Caches" / OPENSU_DISPLAY_NAME,
               "the cache is in Library/Caches");
        expect(config.runtimeDir == "/mac-tmp/" OPENSU_DISPLAY_NAME,
               "TMPDIR holds " OPENSU_DISPLAY_NAME "'s runtime files");
        expect(config.stateDir == config.home / "Library" / "Logs" / OPENSU_DISPLAY_NAME,
               "the logs are in Library/Logs");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "data-dir") {
        expect(config.dataDir == "/xdg-data/opensu",
               "XDG_DATA_HOME holds " OPENSU_DISPLAY_NAME "'s data");
        expect(config.savesDir == "/xdg-data/opensu/saves",
               "save RAM sits in " OPENSU_DISPLAY_NAME "'s data");
        expect(config.retroSystemDir == "/xdg-data/opensu/system",
               "core system files sit in " OPENSU_DISPLAY_NAME "'s data");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "data-dir-default") {
        expect(config.dataDir == config.home / ".local" / "share" / "opensu",
               OPENSU_DISPLAY_NAME "'s data defaults to ~/.local/share/opensu");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "config-dir") {
        expect(config.configDir == "/xdg-config/opensu",
               "XDG_CONFIG_HOME holds " OPENSU_DISPLAY_NAME "'s settings");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "config-dir-default") {
        expect(config.configDir == config.home / ".config" / "opensu",
               OPENSU_DISPLAY_NAME "'s settings default to ~/.config/opensu");
        std::printf("config: all checks passed\n");
        return 0;
    }
    using opensu::config::HomeMode;
    if (which == "home-default" || which == "home-invalid") {
        expect(!config.homeMode, "an unset or unknown home mode is left to the theme");
    } else if (which == "home-standard") {
        expect(config.homeMode == HomeMode::Standard, "standard selects Standard");
    } else if (which == "home-pages") {
        expect(config.homeMode == HomeMode::Pages, "pages selects Pages");
    } else if (which == "default") {
        expect(config.session == "opensu-" + std::to_string(getpid()),
               "the default session is opensu-<pid>");
        expect(!config.sessionInherited, "a default session is not inherited");
    } else {
        expect(config.session == "opensu-test-named", "OPENSU_SESSION names the session");
        expect(config.sessionInherited, "a session from the environment is inherited");
    }
    std::printf("config: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
