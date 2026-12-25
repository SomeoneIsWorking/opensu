#include "activity_call.hpp"
#include "lucent/log.h"
#include "shell_session.hpp"

namespace opensu::app {
namespace {

/// The shell's Activity and the runner's, each in a task of its own: the shell comes to the front
/// over a paused game and sends it back (`game_overlay_activity_task.cpp`). Android tells nothing
/// of a game's windows or focus.
class ActivityTaskSession final : public ShellSession {
  public:
    ActivityTaskSession() = default;
    ActivityTaskSession(const ActivityTaskSession&) = delete;
    ActivityTaskSession& operator=(const ActivityTaskSession&) = delete;
    ActivityTaskSession(ActivityTaskSession&&) = delete;
    ActivityTaskSession& operator=(ActivityTaskSession&&) = delete;
    ~ActivityTaskSession() override {
        const android::ActivityCall call;
        if (!call.ready()) {
            return;
        }
        auto* const reason = static_cast<jstring>(call.env()->CallObjectMethod(
            call.activity(), call.method("endReason", "()Ljava/lang/String;")));
        if (call.takeException().empty() && reason != nullptr) {
            lucent::info("session", "openSU ends: {}", call.string(reason));
        }
    }

    [[nodiscard]] launch::GameWindows* gameWindows() noexcept override {
        return nullptr;
    }
    void hideSteamWindows(bool /*hides*/) override {
    }
    void service() override {
    }
    [[nodiscard]] std::unique_ptr<display::FocusSource> focusSource() override {
        return nullptr;
    }
    [[nodiscard]] bool coversMonitor() const noexcept override {
        return false;
    }
    [[nodiscard]] bool hidesWindow() const noexcept override {
        return false;
    }
    void hideWindow(SDL_Window* /*shell*/, bool /*hidden*/) override {
    }
    [[nodiscard]] std::optional<display::GameDisplaySource> stageDisplay() const override {
        return std::nullopt;
    }
};

} // namespace

std::unique_ptr<ShellSession> openShellSession(const config::Config& /*config*/,
                                               launch::Containment /*containment*/,
                                               bool /*hidden*/) {
    return std::make_unique<ActivityTaskSession>();
}

SessionHelp sessionHelp() noexcept {
    return {
        .run = "  opensu                run the shell in its Activity; a game runs in a task of\n"
               "                        its own, and the shell comes back over it\n",
        .hidden = "  opensu --hidden       the shell with a hidden window, no pads and a free "
                  "control\n"
                  "                        port (logged), for maintainer runs\n",
        .sound = "        --sound         with --hidden, play the UI's and games' sounds on the "
                 "default audio\n"
                 "                        device\n",
        .options = {},
        .environment = {},
    };
}

std::optional<int> runInOwnSession(const config::Config& /*config*/,
                                   const config::Arguments& /*arguments*/,
                                   const std::vector<std::string>& /*args*/) {
    return std::nullopt;
}

int runStageKeeper(const config::Config& /*config*/, const config::StageKeeper& /*keeper*/) {
    lucent::error("session", "this system has no stage for games");
    return 1;
}

} // namespace opensu::app
