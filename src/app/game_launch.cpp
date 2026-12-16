#include "game_launch.hpp"

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>

#include "game_end.hpp"
#include "lucent/log.h"
#include "retro_launch.hpp"

namespace opensu::app {

GameLaunch::~GameLaunch() {
    if (thread_.joinable()) {
        handoff_.forceClose();
    }
}

bool GameLaunch::running() const {
    const std::lock_guard lock{mutex_};
    return running_;
}

bool GameLaunch::runs(const library::Game& game) const {
    const std::lock_guard lock{mutex_};
    return running_ && game_.id == game.id;
}

bool GameLaunch::start(library::Game game, std::vector<std::string> environment, Convert convert,
                       std::optional<library::LaunchSetup> setup) {
    {
        const std::lock_guard lock{mutex_};
        if (running_) {
            return false;
        }
        running_ = true;
        cancelled_ = false;
        game_ = game;
        started_ = std::chrono::system_clock::now();
    }
    // The last launch's thread has only its end left to tell.
    if (thread_.joinable()) {
        thread_.join();
    }
    // The thread owns a copy because it outlives this call.
    thread_ = std::jthread{[this, copy = std::move(game), environment = std::move(environment),
                            convert = std::move(convert), setup = std::move(setup)]() mutable {
        std::string failure;
        std::optional<int> exitStatus;
        // The window belongs to the loop's thread, so the handoff thread only raises flags and the
        // loop does the work.
        std::function<bool()> shown;
        if (hostedLaunch(copy)) {
            shown = [this] {
                const std::optional<RetroSession::Status> status = retro_.status();
                return status && status->shown;
            };
        }
        const launch::Handoff::Hooks hooks{.hide =
                                               [this] {
                                                   mailbox_.postGameRunning(true);
                                               },
                                           .show =
                                               [this] {
                                                   mailbox_.postGameRunning(false);
                                               },
                                           .progress =
                                               [this](const launch::LaunchProgress& progress) {
                                                   mailbox_.postProgress(progress);
                                               },
                                           .ended =
                                               [&exitStatus](int status) {
                                                   exitStatus = status;
                                               },
                                           .shown = std::move(shown),
                                           .embedded =
                                               [this] {
                                                   return embed_.sawWindow();
                                               }};
        bool ready = true;
        if (copy.launch.conversion) {
            const library::RomConversion conversion = *std::exchange(copy.launch.conversion, {});
            const std::optional<std::filesystem::path> zip =
                convert ? convert(conversion, failure) : std::nullopt;
            ready = zip.has_value();
            if (ready) {
                std::ranges::replace(copy.launch.args, conversion.zips.front().string(),
                                     zip->string());
            }
        }
        if (ready) {
            // After the last launch's thread is joined, so its emulator has saved its own settings.
            if (setup) {
                library::writeLaunchSettings(*setup);
            }
            handoff_.start(copy, hooks, environment, failure);
        }
        bool cancelled = false;
        {
            const std::lock_guard lock{mutex_};
            running_ = false;
            cancelled = cancelled_;
            ended_ = copy;
        }
        const EndNotice notice = noticeOf(GameEnd{.title = copy.title,
                                                  .failure = failure,
                                                  .exitStatus = exitStatus,
                                                  .runnerError = retro_.end(),
                                                  .cancelled = cancelled});
        lucent::info("launch", "{} is over: {}", copy.title, notice.text);
        mailbox_.postToast(notice.text, notice.error);
    }};
    return true;
}

std::optional<library::Game> GameLaunch::takeEnded() {
    const std::lock_guard lock{mutex_};
    return std::exchange(ended_, std::nullopt);
}

void GameLaunch::cancel() {
    {
        const std::lock_guard lock{mutex_};
        if (!running_) {
            return;
        }
        cancelled_ = true;
    }
    lucent::info("launch", "cancelling the launch of {}", game_.title);
    handoff_.forceClose();
}

void GameLaunch::close() {
    lucent::info("launch", "closing {} from a menu", game_.title);
    handoff_.forceClose();
}

} // namespace opensu::app
