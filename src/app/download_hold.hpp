// download_hold — on Android, the downloads kept going while the screen is off or another app is in
// front: a notification that says what comes down and how far it is, under which Android leaves the
// process and its network running. Elsewhere nothing suspends openSU.
#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include "downloads_board.hpp"

namespace opensu::app {

/// What the notification says.
struct DownloadNotice {
    std::string text;
    /// In thousandths; nothing while the size is unknown.
    std::optional<int> permille;

    bool operator==(const DownloadNotice&) const = default;
};

/// What to say of `rows`; nothing when none of them runs here and may go on by itself.
[[nodiscard]] std::optional<DownloadNotice> noticeOf(const std::vector<DownloadRow>& rows);

/// Shows `notice`, or takes it down; `download_notice_android.cpp`, else nothing.
void showDownloadNotice(const std::optional<DownloadNotice>& notice);

class DownloadHold {
  public:
    using Clock = std::chrono::steady_clock;

    /// Follows the downloads, telling Android at most once a second. Main loop only.
    void follow(const std::vector<DownloadRow>& rows, Clock::time_point now);
    /// Whether a download goes on in the background.
    [[nodiscard]] bool held() const noexcept {
        return shown_.has_value();
    }

  private:
    std::optional<DownloadNotice> shown_;
    Clock::time_point toldAt_{};
};

} // namespace opensu::app
