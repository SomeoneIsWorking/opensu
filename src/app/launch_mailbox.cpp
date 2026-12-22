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

std::optional<bool> LaunchMailbox::askLicence(const Licence& licence) {
    const std::lock_guard lock{mutex_};
    if (!licence_) {
        licence_ = licence;
    }
    if (*licence_ != licence || !licenceAnswer_) {
        return std::nullopt;
    }
    licence_.reset();
    return std::exchange(licenceAnswer_, std::nullopt);
}

void LaunchMailbox::withdrawLicence(const std::string& gameId) {
    const std::lock_guard lock{mutex_};
    if (licence_ && licence_->gameId == gameId) {
        licence_.reset();
        licenceAnswer_.reset();
    }
}

std::optional<LaunchMailbox::Licence> LaunchMailbox::openLicence() const {
    const std::lock_guard lock{mutex_};
    return licenceAnswer_ ? std::nullopt : licence_;
}

void LaunchMailbox::answerLicence(const std::string& gameId, bool accepted) {
    const std::lock_guard lock{mutex_};
    if (licence_ && licence_->gameId == gameId) {
        licenceAnswer_ = accepted;
    }
}

} // namespace opensu::app
