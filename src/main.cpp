// Command opensu is a gamepad-first shell for a game library. It shows Steam,
// Epic, GOG and emulator ROMs in one grid and launches each title into the
// runtime that already owns it.
//
// It is not an emulator and ships no games: Steam and Legendary keep doing their
// own authentication, downloading and cloud sync.
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <vector>

// Renames main to SDL_main where the OS enters through SDL (Android's Activity).
#include <SDL3/SDL_main.h>

#include "app/host_services.hpp"
#include "app/play_handover.hpp"
#include "app/sdl_log.hpp"
#include "app/shell_app.hpp"
#include "app/shell_session.hpp"
#include "app/shell_window.hpp"
#include "config/arguments.hpp"
#include "config/config.hpp"
#include "fileio/instance_lock.hpp"
#include "library/own_games_command.hpp"
#include "lucent/log.h"
#include "stream/video_coder.hpp"
#include "theme/theme_check.hpp"
#include "update/package_installer.hpp"
#include "update/service_menu.hpp"

namespace {

/// Whether the control channel asks for its token. An Android app's files are out of the reach of
/// the tools that drive it there.
#ifdef __ANDROID__
constexpr bool guardsControl = false;
#else
constexpr bool guardsControl = true;
#endif

void printHelp() {
    const opensu::app::SessionHelp session = opensu::app::sessionHelp();
    const char separator = opensu::config::pathListSeparator;
    std::printf(
        "opensu — a gamepad-first game library shell\n"
        "\n"
        "%.*s"
        "  opensu --render FILE  render one frame to FILE and exit\n"
        "        --keyboard      with --render, draw the keyboard's prompts\n"
        "  opensu --play ID      play the library's game ID, in the " OPENSU_DISPLAY_NAME
        " that runs if one does\n"
        "        --running       with --play, only in one that runs; exits 1 when none took it\n"
        "  opensu --add PATH     add a game's program or shortcut, a ROM, or a folder holding "
        "either\n"
        "  opensu --check-theme FOLDER  say what is wrong with the interface theme in FOLDER;\n"
        "                        exits 1 when anything is\n"
        "%.*s"
        "        --steam         with --hidden, start the Steam client in its mode; end the\n"
        "                        run with POST /quit so Steam shuts down with it\n"
        "%.*s"
        "%.*s"
        "\n"
        "Your own games, in the library from its next listing:\n"
        "%.*s"
        "\n"
        "Environment:\n"
        "  OPENSU_STEAM_ROOTS  '%c'-separated Steam install roots\n"
        "  OPENSU_ROM_ROOTS    '%c'-separated ROM roots (discovered when unset)\n"
        "  OPENSU_EMULATORS    system=program arg {rom};system2=program\n"
        "  OPENSU_WIDTH        window width in dp, pixels with --hidden (default 1280)\n"
        "  OPENSU_HEIGHT       window height in dp, pixels with --hidden (default 800)\n"
        "  OPENSU_DISPLAY_SCALE  pixels per dp a hidden window is laid out for (default 1)\n"
        "  OPENSU_HOME_MODE    home grid: standard (scrolling, default) or pages\n"
        "                      (pages with peeks and page dots)\n"
        "  OPENSU_ASSETS       directory holding the typeface (default ../share/opensu\n"
        "                      beside the executable)\n"
        "  OPENSU_CONTROL_PORT control channel port (default 7311)\n"
        "  OPENSU_LAN_PORT     port other " OPENSU_DISPLAY_NAME "s"
        " reach this one on with LAN on\n"
        "                      (default 7312; a hidden run takes a free one)\n"
        "%.*s"
        "\n"
        "Control channel, on loopback only:\n"
        "  GET  /state       the shell's state as JSON\n"
        "  POST /input       a button name: up down left right a b x y l1 r1\n"
        "                    select start guide\n"
        "  GET  /frame.png   the next frame, as PNG bytes\n"
        "  GET  /frame.rgba  the next frame, as raw RGBA bytes; its size in\n"
        "                    X-OpenSU-Width and X-OpenSU-Height\n"
        "  POST /record      FPS PATH: every frame written raw to PATH at FPS\n"
        "  POST /record/stop end the record and close PATH\n"
        "  POST /quit        close the shell\n",
        static_cast<int>(session.run.size()), session.run.data(),
        static_cast<int>(session.hidden.size()), session.hidden.data(),
        static_cast<int>(session.sound.size()), session.sound.data(),
        static_cast<int>(session.options.size()), session.options.data(),
        static_cast<int>(opensu::library::own::gamesUsage.size()),
        opensu::library::own::gamesUsage.data(), separator, separator,
        static_cast<int>(session.environment.size()), session.environment.data());
}

/// `--check-theme`: every problem on a line of its own.
int checkTheme(const std::string& folder) {
    const std::filesystem::path whole = std::filesystem::weakly_canonical(folder);
    const std::vector<std::string> problems = opensu::theme::problemsOf(whole);
    for (const std::string& problem : problems) {
        std::printf("%s: %s\n", whole.filename().string().c_str(), problem.c_str());
    }
    if (problems.empty()) {
        std::printf("%s: fine\n", whole.filename().string().c_str());
    }
    return problems.empty() ? 0 : 1;
}

/// `path` from the root, as another process reads it.
std::string absolutePath(const std::string& path) {
    std::error_code error;
    const std::filesystem::path whole = std::filesystem::absolute(path, error);
    return error ? path : whole.string();
}

} // namespace

int main(int argc, char** argv) try {
    // Lucent reads its own debug channels from the environment, so there is
    // nothing to initialise here. Everything else is read once, by config::read.
    const opensu::config::Config config = opensu::config::read();
    const std::vector<std::string> args(argv + 1, argv + argc);
    namespace own = opensu::library::own;
    const bool gamesCommand = !args.empty() && args.front() == own::gamesCommand;
    const opensu::config::Arguments arguments =
        gamesCommand ? opensu::config::Arguments{} : opensu::config::Arguments::parse(args);
    if (arguments.help) {
        printHelp();
        return 0;
    }
    if (arguments.checkTheme) {
        return checkTheme(*arguments.checkTheme);
    }
    // Its output is the stage's log; it never touches the shell's.
    if (arguments.stageKeeper) {
        return opensu::app::runStageKeeper(config, *arguments.stageKeeper);
    }
    if (arguments.videoCoder) {
        return opensu::stream::runVideoCoder(*arguments.videoCoder);
    }
    if (config.formerLocations) {
        config.locations().adopt(*config.formerLocations);
    }
    std::error_code stateError;
    std::filesystem::create_directories(config.logFile.parent_path(), stateError);
    lucent::set_log_outputs(
        {.file = config.logFile.string(), .max_bytes = opensu::config::logFileBytes});
    if (stateError) {
        lucent::warn(OPENSU_DISPLAY_NAME, "cannot create {}: {}", config.stateDir.string(),
                     stateError.message());
    }
    const opensu::app::SdlLog sdlLog;

    if (arguments.switchToSession) {
        const std::string refused = opensu::app::HostServices::switchToSession(config);
        if (!refused.empty()) {
            lucent::error(OPENSU_DISPLAY_NAME, "cannot switch to the session: {}", refused);
        }
        return refused.empty() ? 0 : 1;
    }

    if (gamesCommand) {
        return own::runGamesCommand(std::span{args}.subspan(1),
                                    own::Records{own::recordsFile(config.dataDir)}, std::cout,
                                    std::cerr);
    }
    const std::optional<std::string>& renderPath = arguments.renderPath;

    if (arguments.play && arguments.onlyRunning) {
        // Its lock is free when none runs, and is let go again here.
        const opensu::fileio::InstanceLock probe{config.runtimeDir / "instance.lock"};
        return !probe.held() && opensu::app::playInRunning(config, *arguments.play) ? 0 : 1;
    }

    // One openSU at a time: a second would run a second shell and a second Steam client.
    const bool interactive =
        !renderPath && !arguments.hidden && !config.insideGamescope && !config.sessionInherited;
    // An update installed for this start runs instead of this version; a run Gamescope or the
    // session started is already the version that starts.
    if (!renderPath && !config.insideGamescope && !config.sessionInherited) {
        opensu::update::startStagedInstall(config.executable, argv);
    }
    std::optional<opensu::fileio::InstanceLock> lock;
    if (interactive) {
        lock.emplace(config.runtimeDir / "instance.lock");
        if (!lock->held()) {
            if (arguments.play) {
                return opensu::app::playInRunning(config, *arguments.play) ? 0 : 1;
            }
            if (arguments.add) {
                return opensu::app::addInRunning(config, absolutePath(*arguments.add)) ? 0 : 1;
            }
            lucent::info(OPENSU_DISPLAY_NAME,
                         "another " OPENSU_DISPLAY_NAME " is running; leaving it to it");
            return 0;
        }
    }

    if (interactive) {
        opensu::update::placeServiceMenu(config.executable, config.program, config.xdgDataHome);
        if (const std::optional<int> status =
                opensu::app::runInOwnSession(config, arguments, args)) {
            return *status;
        }
    }

    // A frame rendered to a file is a maintainer run, as a hidden one is: no stage, no ports.
    const bool maintainer = arguments.hidden || renderPath.has_value();
    opensu::app::Settings settings{
        .width = config.width,
        .height = config.height,
        .scale = {.stated = config.displayScale,
                  .unscaled = config.insideGamescope,
                  .connector = config.insideGamescope},
        .controlPort = maintainer ? std::uint16_t{0} : config.controlPort,
        .lanPort = maintainer ? std::uint16_t{0} : config.lanPort,
        .controlChannel = config.controlChannel,
        .guardsControl = !maintainer && guardsControl,
        .homeMode = config.homeMode,
        .television = config.television,
        .hidden = maintainer,
        .loginSession = arguments.loginSession,
        .startSteam = arguments.startsSteam(),
        .opensSession = !renderPath && arguments.opensSession(),
        .playSounds = arguments.playsSounds(),
        .silencesGames = maintainer && !arguments.sound && !config.namesSink,
        .play = arguments.play,
        .add = arguments.add ? std::optional{absolutePath(*arguments.add)} : std::nullopt,
    };
    opensu::app::ShellWindow::keepTurningInBackground();
    opensu::app::ShellApp shell{settings, config};

    // Rendering one frame to a file needs no window, which is how the layout can
    // be looked at without a compositor.
    if (renderPath) {
        return shell.renderToFile(*renderPath, arguments.keyboardPrompts) ? 0 : 1;
    }
    return shell.run();
} catch (const std::exception& failure) {
    lucent::error(OPENSU_DISPLAY_NAME, "stopped by an error: {}", failure.what());
    return 1;
}
