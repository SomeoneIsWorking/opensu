#include "shell_session.hpp"

#include <chrono>
#include <memory>
#include <optional>
#include <string>

#include "host/desktop_request.hpp"
#include "host/input_plumber.hpp"
#include "host/login_session_end.hpp"
#include "host/runner.hpp"
#include "host/session_mode.hpp"
#include "lucent/log.h"
#include "session/compositor_session.hpp"
#include "session/game_stage.hpp"
#include "session/gamescope_windows.hpp"
#include "session/login_session.hpp"
#include "session/monitor.hpp"
#include "session/nested_window_hiding.hpp"
#include "session/steam_window_hiding.hpp"

namespace paintedwall::app {
namespace {

constexpr auto stageWait = std::chrono::seconds{10};

/// The stage games run on, up and reporting its display; null, with the reason logged, when it
/// cannot be started.
std::unique_ptr<session::GameStage> openStage(const config::Config& config,
                                              launch::Containment containment) {
    const std::optional<display::Output> output = session::readMonitor();
    if (!output) {
        lucent::error("stage", "no display to size the stage by; games show beside Painted Wall");
        return nullptr;
    }
    auto stage = std::make_unique<session::GameStage>(session::GameStage::Options{
        .session = config.session,
        .gamescope = config.gamescope,
        .logDir = config.stateDir,
        .runtimeDir = config.runtimeDir,
        .containment = containment,
        .output = *output,
        .restarts = {},
    });
    if (!stage->waitForDisplay(stageWait)) {
        lucent::error("stage", "the stage did not come up; games show beside Painted Wall");
        return nullptr;
    }
    return stage;
}

class GamescopeShellSession final : public ShellSession {
  public:
    GamescopeShellSession(const config::Config& config, launch::Containment containment,
                          bool hostsGames)
        : shellDisplay_{config.x11Display},
          stage_{hostsGames ? openStage(config, containment) : nullptr},
          gameDisplay_{stage_ ? *stage_->display() : ownGameDisplay(config)},
          windows_{gameDisplay_.x11Display}, steamWindowHiding_{gameDisplay_.x11Display} {
        if (!config.desktopWaylandDisplay.empty()) {
            nestedHiding_.emplace(shellDisplay_);
        }
    }

    launch::GameWindows* gameWindows() noexcept override {
        return &windows_;
    }
    void hideSteamWindows(bool hides) override {
        steamWindowHiding_.hide(hides);
    }
    std::unique_ptr<display::FocusSource> focusSource() override {
        return std::make_unique<session::GamescopeWindows>(gameDisplay_.x11Display);
    }
    bool coversMonitor() const noexcept override {
        return true;
    }
    bool hidesWindow() const noexcept override {
        return nestedHiding_.has_value();
    }
    void hideWindow(SDL_Window* /*shell*/, bool hidden) override {
        if (nestedHiding_) {
            nestedHiding_->hide(hidden);
        }
    }
    std::optional<display::GameDisplay> stageDisplay() const override {
        if (!stage_) {
            return std::nullopt;
        }
        return gameDisplay_;
    }

  private:
    std::string shellDisplay_;
    std::unique_ptr<session::GameStage> stage_;
    display::GameDisplay gameDisplay_;
    session::GamescopeWindows windows_;
    session::SteamWindowHiding steamWindowHiding_;
    /// Only a Gamescope nested on a desktop has a window there to hide.
    std::optional<session::NestedWindowHiding> nestedHiding_;
};

} // namespace

std::unique_ptr<ShellSession> openShellSession(const config::Config& config,
                                               launch::Containment containment, bool hostsGames) {
    if (!config.insideGamescope) {
        return nullptr;
    }
    return std::make_unique<GamescopeShellSession>(config, containment, hostsGames);
}

int runStageKeeper(const config::Config& config, const std::string& report) {
    return session::runStageKeeper(report, ownGameDisplay(config));
}

SessionHelp sessionHelp() noexcept {
    return {
        .run = "  paintedwall                run the shell; from a desktop it starts its own\n"
               "                        Gamescope, and Steam and games run inside it\n",
        .hidden = "  paintedwall --hidden       the shell with an unmapped window, no Gamescope, "
                  "no pads\n"
                  "                        and a free control port (logged), for maintainer runs\n",
        .sound = "        --sound         with --hidden, play the UI sounds on the default audio\n"
                 "                        device (PIPEWIRE_NODE can move them to another sink)\n",
        .options =
            "  paintedwall --session      Painted Wall is the login session, started by the "
            "display manager\n"
            "                        on a top-level Gamescope; the power list offers Switch to\n"
            "                        desktop\n",
        .environment =
            "  PAINTEDWALL_SESSION      name of the session's scopes (default paintedwall-<pid>)\n",
    };
}

std::optional<int> runInOwnSession(const config::Config& config, const config::Arguments& arguments,
                                   const std::vector<std::string>& args) {
    // Without a Gamescope of its own, paintedwall makes one and runs inside it, so that Steam and
    // every game share the one compositor that closing paintedwall ends. Held here, not by the
    // shell: the shell dies with its display when the session is stopped.
    const std::unique_ptr<host::ReadablePads> pads = host::makeReadablePads(host::systemRunner());
    session::CompositorSession session{config.session,
                                       config.gamescope,
                                       config.stateDir,
                                       launch::chooseContainment(),
                                       host::DesktopRequest{config.desktopRequest},
                                       config.desktopWaylandDisplay};
    if (arguments.loginSession) {
        // No display yet: Gamescope takes the seat at the native mode.
        session::LoginSession login{
            std::move(session),
            host::LoginSessionEnd{host::systemRunner(), host::selectorPath,
                                  host::DesktopRequest{config.desktopRequest}},
            config.executablePath};
        return login.run(args);
    }
    std::optional<display::Output> output = session::readMonitor();
    if (!output) {
        lucent::error("session", "no display to read the monitor from");
        return 1;
    }
    output->scale = config.displayScale.value_or(output->scale);
    return session.run(*output, args);
}

} // namespace paintedwall::app
