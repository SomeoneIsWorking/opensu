#include "launch_mailbox.hpp"

#include <utility>

namespace opensu::app {

void LaunchMailbox::postProgress(const launch::LaunchProgress& progress) {
    const std::lock_guard lock{mutex_};
    progress_ = progress;
}

void LaunchMailbox::postToast(std::string text, bool error) {
    const std::lock_guard lock{mutex_};
    toast_ = Toast{std::move(text), error};
}

std::optional<launch::LaunchProgress> LaunchMailbox::takeProgress() {
    const std::lock_guard lock{mutex_};
    return std::exchange(progress_, std::nullopt);
}

std::optional<LaunchMailbox::Toast> LaunchMailbox::takeToast() {
    const std::lock_guard lock{mutex_};
    return std::exchange(toast_, std::nullopt);
}

std::optional<launch::SteamLaunchReply> LaunchMailbox::ask(const Question& question) {
    const std::lock_guard lock{mutex_};
    if (!question_) {
        question_ = question;
    }
    if (*question_ != question || !answer_) {
        return std::nullopt;
    }
    question_.reset();
    return std::exchange(answer_, std::nullopt);
}

void LaunchMailbox::withdrawQuestion(const std::string& gameId) {
    const std::lock_guard lock{mutex_};
    if (question_ && question_->gameId == gameId) {
        question_.reset();
        answer_.reset();
    }
}

std::optional<LaunchMailbox::Question> LaunchMailbox::openQuestion() const {
    const std::lock_guard lock{mutex_};
    return answer_ ? std::nullopt : question_;
}

void LaunchMailbox::answer(const std::string& gameId, launch::SteamLaunchReply reply) {
    const std::lock_guard lock{mutex_};
    if (question_ && question_->gameId == gameId) {
        answer_ = std::move(reply);
    }
}

} // namespace opensu::app
