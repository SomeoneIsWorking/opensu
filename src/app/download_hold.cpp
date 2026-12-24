#include "download_hold.hpp"

#include <algorithm>

#include "downloads_controller.hpp"

namespace opensu::app {
namespace {

/// The player asked for it and it comes down here: not the arcade cores' lists openSU fetches on
/// its own, nor an install on another device.
bool playersOwn(const DownloadRow& row) {
    return row.kind != DownloadKind::RomsetList && row.kind != DownloadKind::LanInstall;
}

bool moves(const DownloadRow& row) {
    return row.state == DownloadState::Downloading || row.state == DownloadState::Installing;
}

} // namespace

std::optional<DownloadNotice> noticeOf(const std::vector<DownloadRow>& rows) {
    const DownloadRow* first = nullptr;
    int more = 0;
    bool paused = false;
    for (const DownloadRow& row : rows) {
        paused = paused || (playersOwn(row) && row.state == DownloadState::Paused);
        if (!playersOwn(row) || (!moves(row) && row.state != DownloadState::Queued)) {
            continue;
        }
        if (first == nullptr) {
            first = &row;
        } else {
            ++more;
        }
    }
    // A queue behind a paused download moves only when the player says so.
    if (first == nullptr || (paused && !moves(*first))) {
        return std::nullopt;
    }
    DownloadNotice notice{.text = first->title, .permille = {}};
    if (const std::string figures = entryOf(*first).figures; !figures.empty()) {
        notice.text += "  ·  " + figures;
    }
    if (more > 0) {
        notice.text += "  ·  " + std::to_string(more) + " more";
    }
    if (first->fraction) {
        notice.permille = static_cast<int>(std::clamp(*first->fraction, 0.0, 1.0) * 1000.0);
    }
    return notice;
}

void DownloadHold::follow(const std::vector<DownloadRow>& rows, Clock::time_point now) {
    std::optional<DownloadNotice> notice = noticeOf(rows);
    if (notice == shown_) {
        return;
    }
    if (notice && shown_ && now - toldAt_ < std::chrono::seconds{1}) {
        return;
    }
    shown_ = std::move(notice);
    toldAt_ = now;
    showDownloadNotice(shown_);
}

} // namespace opensu::app
