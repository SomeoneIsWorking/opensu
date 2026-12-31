#include "shell_session.hpp"

#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include <SDL3/SDL_video.h>

#include "host/desktop_request.hpp"
#include "host/input_plumber.hpp"
#include "host/login_session_end.hpp"
#include "host/runner.hpp"
#include "host/session_mode.hpp"
#include "lucent/log.h"
#include "session/compositor_session.hpp"
#include "session/game_stages.hpp"
#include "session/gamescope_windows.hpp"
#include "session/login_session.hpp"
#include "session/monitor.hpp"
#include "session/steam_window_hiding.hpp"

namespace opensu::app {
namespace {

/// A machine busy with something else takes this long to start it; one that keeps ending is told at
/// once.
constexpr auto stageWait = std::chrono::seconds{60};

/// The stages games run on, the shared one up. Throws std::runtime_error when it cannot
/// be started.
std::unique_ptr<session::GameStages> openStages(const config::Config& config,
                                                launch::Containment containment) {
    const std::optional<display::Output> output = session::readMonitor();
    if (!output) {
        throw std::runtime_error{"no display to size the game stage by"};
    }
    auto stages = std::make_unique<session::GameStages>(session::GameStage::Options{
        .session = config.session,
        .gamescope = config.gamescope,
        .logDir = config.stateDir,
        .runtimeDir = config.runtimeDir,
        .containment = containment,
        .output = *output,
        .restarts = {},
    });
    if (!stages->waitForShared(stageWait)) {
        throw std::runtime_error{"the game stage did not come up"};
    }
    return stages;
}

class GamescopeShellSession final : public ShellSession {
  public:
    GamescopeShellSession(const config::Config& config, launch::Containment containment)
        : onDesktop_{!config.insideGamescope},
          pads_{onDesktop_ ? host::makeReadablePads(host::systemRunner()) : nullptr},
          stages_{openStages(config, containment)}, windows_{stages_->shared()},
          steamWindowHiding_{stages_->shared()} {
    }

    launch::GameWindows* gameWindows() noexcept override {
        return &windows_;
    }
    void hideSteamWindows(bool hides) override {
        steamWindowHiding_.hide(hides);
    }
    void service() override {
        steamWindowHiding_.service();
    }
    std::unique_ptr<display::FocusSource> focusSource() override {
        return std::make_unique<session::GamescopeWindows>(stages_->front());
    }
    bool coversMonitor() const noexcept override {
        return true;
    }
    bool hidesWindow() const noexcept override {
        return onDesktop_;
    }
    void hideWindow(SDL_Window* shell, bool hidden) override {
        if (!onDesktop_) {
            return;
        }
        if (hidden) {
            SDL_HideWindow(shell);
        } else {
            SDL_ShowWindow(shell);
        }
    }
    std::optional<display::GameDisplaySource> stageDisplay() const override {
        return stages_->front();
    }
    std::optional<display::GameDisplaySource> sharedStage() const override {
        return stages_->shared();
    }
    launch::GamePlaces* gamePlaces() noexcept override {
        return stages_.get();
    }
    void showGame(const std::string& id) override {
        stages_->show(id);
    }
    void startGamesAt(const display::Output& output) override {
        stages_->startAt(output);
    }

  private:
    /// A window on a desktop, which can leave it; not the login session's Gamescope.
    bool onDesktop_;
    /// On a desktop the run's own; a login session's are held around its Gamescope.
    std::unique_ptr<host::ReadablePads> pads_;
    std::unique_ptr<session::GameStages> stages_;
    session::GamescopeWindows windows_;
    session::SteamWindowHiding steamWindowHiding_;
};

} // namespace

std::unique_ptr<ShellSession> openShellSession(const config::Config& config,
                                               launch::Containment containment, bool without) {
    if (without) {
        return nullptr;
    }
    return std::make_unique<GamescopeShellSession>(config, containment);
}

int runStageKeeper(const config::Config& config, const config::StageKeeper& keeper) {
    return session::runStageKeeper(keeper.report, ownGameDisplay(config), keeper.owner);
}

SessionHelp sessionHelp() noexcept {
    return {
        .run = "  opensu                run the shell in a window; Steam and games run on\n"
               "                        its own headless Gamescope, shown in the window\n",
        .hidden = "  opensu --hidden       the shell with an unmapped window, no Gamescope, "
                  "no pads\n"
                  "                        and a free control port (logged), for maintainer runs\n"
                  "        --stage         with --hidden, run games on a Gamescope of its own, as "
                  "an\n"
                  "                        ordinary run does\n",
        .sound = "        --sound         with --hidden, play the UI's and games' sounds on the "
                 "default audio\n"
                 "                        device (PIPEWIRE_NODE can move them to another sink)\n",
        .options =
            "  opensu --session      " OPENSU_DISPLAY_NAME " is the login session, started by the "
            "display manager\n"
            "                        on a top-level Gamescope; the power list offers Switch to\n"
            "                        desktop\n"
            "  opensu --switch-to-session  from the desktop, sign in to " OPENSU_DISPLAY_NAME
            "'s session\n"
            "                        once session mode is installed (Power, Install session "
            "mode)\n",
        .environment =
            "  OPENSU_SESSION      name of the session's scopes (default opensu-<pid>)\n",
    };
}

std::optional<int> runInOwnSession(const config::Config& config, const config::Arguments& arguments,
                                   const std::vector<std::string>& args) {
    // On a desktop the shell is a window there; only a login session needs a compositor.
    if (!arguments.loginSession) {
        return std::nullopt;
    }
    // Held here, not by the shell: the shell dies with its display when the session is stopped.
    const std::unique_ptr<host::ReadablePads> pads = host::makeReadablePads(host::systemRunner());
    session::CompositorSession session{config.session, config.gamescope, config.stateDir,
                                       launch::chooseContainment(),
                                       host::DesktopRequest{config.desktopRequest}};
    // No display yet: Gamescope takes the seat at the native mode.
    session::LoginSession login{std::move(session),
                                host::LoginSessionEnd{host::systemRunner(), host::selectorPath,
                                                      host::DesktopRequest{config.desktopRequest}},
                                config.executablePath};
    return login.run(args);
}

} // namespace opensu::app
