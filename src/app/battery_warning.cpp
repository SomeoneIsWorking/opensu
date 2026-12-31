#include "battery_warning.hpp"

#include <utility>

namespace opensu::app {
namespace {

/// The one card of a machine's battery; `device` is empty for this machine.
std::string subjectOf(const std::string& device) {
    return "battery:" + device;
}

ui::Notice noticeOf(const std::string& device, const lan::wire::BatteryNews& news) {
    const std::string level = std::to_string(news.percent) + "%";
    const bool last = news.percent <= BatteryWarning::lastPercent;
    ui::Notice notice{.heading = device.empty() ? "Battery" : "Battery of " + device,
                      .icon = ui::Icon::QuickPower,
                      .subject = subjectOf(device)};
    if (news.plugged) {
        notice.title = "Draining on the charger";
        notice.text = level + " left. The charger is too weak";
    } else {
        if (last) {
            notice.hold = BatteryWarning::lastHold;
        }
        notice.title = level + " left";
        notice.text = last ? "Save the game and connect a charger" : "Connect a charger";
    }
    return notice;
}

} // namespace

void BatteryWarning::service(const std::optional<device::BatteryStatus>& battery,
                             Clock::time_point now) {
    std::vector<Received> received;
    {
        const std::lock_guard lock{mutex_};
        received.swap(received_);
    }
    for (const Received& other : received) {
        hooks_.show(noticeOf(other.device, other.news));
    }
    if (!battery) {
        return;
    }
    if (!battery->plugged) {
        drainTold_ = false;
    }
    if (battery->charging) {
        if (toldAt_ || drainsSince_) {
            hooks_.drop(subjectOf({}));
        }
        drainsSince_.reset();
    } else if (!battery->plugged) {
        drainsSince_.reset();
    } else if (!drainsSince_) {
        drainsSince_ = now;
    }
    // A little more than the level, so that a charge that comes and goes does not tell it again.
    constexpr int margin = 3;
    if (toldAt_ && battery->percent >= *toldAt_ + margin) {
        toldAt_ = *toldAt_ == lastPercent && battery->percent < lowPercent + margin
                      ? std::optional{lowPercent}
                      : std::nullopt;
    }
    if (battery->charging) {
        return;
    }
    const std::optional<int> level = battery->percent <= lastPercent  ? std::optional{lastPercent}
                                     : battery->percent <= lowPercent ? std::optional{lowPercent}
                                                                      : std::nullopt;
    const bool drains = drainsSince_ && !drainTold_ && now - *drainsSince_ >= drainPatience;
    if (drains || (level && (!toldAt_ || *level < *toldAt_))) {
        if (level) {
            toldAt_ = level;
        }
        drainTold_ = drainTold_ || drains;
        const News news{.percent = battery->percent, .plugged = drains};
        hooks_.show(noticeOf({}, news));
        hooks_.tellPeers(news);
    }
}

void BatteryWarning::received(const std::string& device, const News& news) {
    const std::lock_guard lock{mutex_};
    received_.push_back({device, news});
}

} // namespace opensu::app
