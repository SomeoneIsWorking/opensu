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
    const paintedwall::config::Config& config = paintedwall::config::read();
    const std::string which{argv[1]};
    using paintedwall::clock::timeFormatIs24Hour;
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
        expect(config.displayScale == 2.625F, "PAINTEDWALL_DISPLAY_SCALE is read");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "display-scale-default") {
        expect(!config.displayScale, "no scale is stated unless told");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "battery-stand-in") {
        using paintedwall::config::batteryStandInOf;
        expect(config.batteryStandIn && config.batteryStandIn->percent == 37 &&
                   config.batteryStandIn->charging,
               "PAINTEDWALL_BATTERY is read");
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
        using paintedwall::config::gamescopeBeside;
        const std::filesystem::path rel{PAINTEDWALL_GAMESCOPE_RELATIVE};
        expect(gamescopeBeside("/prefix/bin/paintedwall") == "/prefix" / rel,
               "an installed paintedwall finds the fork under its prefix");
        expect(gamescopeBeside("/build/src/paintedwall") == "/build" / rel,
               "a build-tree paintedwall finds the staged fork under the build directory");
        expect(gamescopeBeside("").empty(), "an unknown executable has no fork");
        expect(paintedwall::config::dbusProxyBeside("/prefix/bin/paintedwall") ==
                   "/prefix" / std::filesystem::path{PAINTEDWALL_DBUS_PROXY_RELATIVE},
               "an installed paintedwall finds the proxy fork under its prefix");
        expect(config.dbusProxy.filename() == "xdg-dbus-proxy", "the config names the proxy");
        expect(config.gamescope.filename() == "gamescope", "the config names the fork binary");
        expect(paintedwall::config::helperBeside("/prefix/bin/paintedwall", "paintedwall-retro") ==
                       std::filesystem::path{"/prefix/bin"} /
                           (std::string{"paintedwall-retro"} + PAINTEDWALL_EXECUTABLE_SUFFIX) &&
                   paintedwall::config::helperBeside("", "paintedwall-retro").empty(),
               "the libretro runner sits beside paintedwall");
        expect(config.retroRunner.stem() == "paintedwall-retro", "the config names the runner");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "runtime") {
        expect(config.runtimeDir == "/xdg-runtime/paintedwall",
               "XDG_RUNTIME_DIR holds Painted Wall's files");
        expect(config.desktopRequest == "/xdg-runtime/paintedwall/desktop",
               "the desktop request is a runtime file");
        expect(config.gameOutputDir == "/xdg-runtime/paintedwall/games",
               "launched games' output is kept under the runtime directory");
        expect(config.retroControl == "/xdg-runtime/paintedwall/retro-1.json",
               "PAINTEDWALL_RETRO_CONTROL names the runner's control file");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "paths") {
        using Paths = std::vector<std::filesystem::path>;
        expect(config.romRoots == Paths{"/roms/a", "/roms/b"},
               "PAINTEDWALL_ROM_ROOTS splits on ':', dropping empty entries");
        expect(config.executablePath.size() >= 3 &&
                   Paths(config.executablePath.begin(), config.executablePath.begin() + 3) ==
                       Paths{"/bin-a", "/bin-b", config.home / ".local/bin"},
               "PATH splits on ':', then the user's own bin folder a desktop launch leaves out");
        expect(config.logFile == config.stateDir / "paintedwall.log",
               "the log file is a state file");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "state-dir") {
        expect(config.stateDir == "/xdg-state/paintedwall",
               "XDG_STATE_HOME holds Painted Wall's logs");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "runtime-default") {
        expect(config.runtimeDir == "/run/user/" + std::to_string(getuid()) + "/paintedwall",
               "without XDG_RUNTIME_DIR, the user's /run/user folder");
        expect(config.retroControl.empty(), "no control file outside a launch");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "library-dirs") {
        const std::filesystem::path support = config.home / "Library" / "Application Support";
        expect(config.configDir == support / "Painted Wall" &&
                   config.dataDir == support / "Painted Wall",
               "settings and data are in Application Support");
        expect(config.savesDir == support / "Painted Wall" / "saves",
               "save RAM sits in Painted Wall's data");
        expect(config.cacheDir == config.home / "Library" / "Caches" / "Painted Wall",
               "the cache is in Library/Caches");
        expect(config.runtimeDir == "/mac-tmp/Painted Wall",
               "TMPDIR holds Painted Wall's runtime files");
        expect(config.stateDir == config.home / "Library" / "Logs" / "Painted Wall",
               "the logs are in Library/Logs");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "data-dir") {
        expect(config.dataDir == "/xdg-data/paintedwall",
               "XDG_DATA_HOME holds Painted Wall's data");
        expect(config.savesDir == "/xdg-data/paintedwall/saves",
               "save RAM sits in Painted Wall's data");
        expect(config.retroSystemDir == "/xdg-data/paintedwall/system",
               "core system files sit in Painted Wall's data");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "data-dir-default") {
        expect(config.dataDir == config.home / ".local" / "share" / "paintedwall",
               "Painted Wall's data defaults to ~/.local/share/paintedwall");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "config-dir") {
        expect(config.configDir == "/xdg-config/paintedwall",
               "XDG_CONFIG_HOME holds Painted Wall's settings");
        std::printf("config: all checks passed\n");
        return 0;
    }
    if (which == "config-dir-default") {
        expect(config.configDir == config.home / ".config" / "paintedwall",
               "Painted Wall's settings default to ~/.config/paintedwall");
        std::printf("config: all checks passed\n");
        return 0;
    }
    using paintedwall::config::HomeMode;
    if (which == "home-default" || which == "home-invalid") {
        expect(!config.homeMode, "an unset or unknown home mode is left to the theme");
    } else if (which == "home-standard") {
        expect(config.homeMode == HomeMode::Standard, "standard selects Standard");
    } else if (which == "home-pages") {
        expect(config.homeMode == HomeMode::Pages, "pages selects Pages");
    } else if (which == "default") {
        expect(config.session == "paintedwall-" + std::to_string(getpid()),
               "the default session is paintedwall-<pid>");
        expect(!config.sessionInherited, "a default session is not inherited");
    } else {
        expect(config.session == "paintedwall-test-named", "PAINTEDWALL_SESSION names the session");
        expect(config.sessionInherited, "a session from the environment is inherited");
    }
    std::printf("config: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
