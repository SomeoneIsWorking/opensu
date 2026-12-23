// launch_mailbox — what the launch and sign-in threads hand the main loop: whether a game runs,
// that a game showed its window, the launch's latest progress, a question a launch waits on
// and a toast. The threads only post here; the loop takes and applies, as the window and the
// shell belong to it.
#pragma once

#include <atomic>
#include <mutex>
#include <optional>
#include <string>

#include "launch/launch_progress.hpp"
#include "launch/steam_gate.hpp"

namespace opensu::app {

class LaunchMailbox {
  public:
    struct Toast {
        std::string text{};
        bool error{false};
    };

    /// A launch waiting on the player's answer to what Steam asks.
    struct Question {
        std::string gameId{};
        std::string title{};
        launch::SteamLaunchQuestion asked{};

        bool operator==(const Question&) const = default;
    };

    // Any thread.
    void postGameRunning(bool running) noexcept {
        gameRunning_.store(running);
    }
    /// A game showed its window, the first here or one beside others.
    void postShown() noexcept {
        shown_.store(true);
    }
    void postProgress(const launch::LaunchProgress& progress);
    /// A later toast replaces one not yet taken.
    void postToast(std::string text, bool error);
    /// Asks the player `question`, one launch's at a time; the answer once there is one, which is
    /// then taken. Asked again until then.
    [[nodiscard]] std::optional<launch::SteamLaunchReply> ask(const Question& question);
    /// The launch of `gameId` is over: its question, if it stands, goes.
    void withdrawQuestion(const std::string& gameId);

    // The loop.
    [[nodiscard]] bool gameRunning() const noexcept {
        return gameRunning_.load();
    }
    /// Whether a game showed its window since last asked.
    [[nodiscard]] bool takeShown() noexcept {
        return shown_.exchange(false);
    }
    [[nodiscard]] std::optional<launch::LaunchProgress> takeProgress();
    [[nodiscard]] std::optional<Toast> takeToast();
    /// The question the player has not answered yet.
    [[nodiscard]] std::optional<Question> openQuestion() const;
    /// The player's answer to the question about `gameId`.
    void answer(const std::string& gameId, launch::SteamLaunchReply reply);

  private:
    std::atomic<bool> gameRunning_{false};
    std::atomic<bool> shown_{false};
    mutable std::mutex mutex_;
    std::optional<launch::LaunchProgress> progress_;
    std::optional<Toast> toast_;
    std::optional<Question> question_;
    std::optional<launch::SteamLaunchReply> answer_;
};

} // namespace opensu::app
