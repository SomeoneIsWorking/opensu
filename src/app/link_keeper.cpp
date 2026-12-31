#include "link_keeper.hpp"

#include <utility>

#include "lucent/log.h"
#include "stream/link_hold.hpp"

namespace opensu::app {
namespace {

constexpr std::chrono::seconds lookEvery{1};
/// A network joined again during a stream comes with the system's own scans.
constexpr std::chrono::minutes holdAgain{2};

} // namespace

LinkKeeper::LinkKeeper(host::RootHelper* helper, std::function<bool()> streams)
    : helper_{helper}, streams_{std::move(streams)} {
}

LinkKeeper::~LinkKeeper() {
    if (asking_.valid()) {
        asking_.wait();
    }
    if (held_) {
        stream::holdLink(false);
    }
    if (scans_ == false && canHoldScans()) {
        static_cast<void>(helper_->wifiScans(true));
    }
}

bool LinkKeeper::canHoldScans() const {
    return helper_ != nullptr && helper_->installed();
}

bool LinkKeeper::asksToHold(bool stalls) {
    if (asked_ || !stalls || helper_ == nullptr || helper_->installed() ||
        !helper_->installBlocker().empty()) {
        return false;
    }
    asked_ = true;
    return true;
}

void LinkKeeper::service(Clock::time_point now) {
    if (now < lookAt_) {
        return;
    }
    lookAt_ = now + lookEvery;
    const bool wanted = streams_();
    if (wanted != held_) {
        held_ = wanted;
        stream::holdLink(wanted);
    }
    if (asking_.valid()) {
        if (asking_.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
            return;
        }
        if (const std::string why = asking_.get(); !why.empty()) {
            lucent::warn("stream", "{}", why);
        }
    }
    const bool scans = !wanted;
    if ((scans_ == scans && (scans || now - askedAt_ < holdAgain)) || !canHoldScans()) {
        return;
    }
    if (scans_ != scans) {
        lucent::info("stream", "Wi-Fi {} for other networks", scans ? "may look" : "does not look");
    }
    scans_ = scans;
    askedAt_ = now;
    asking_ = std::async(std::launch::async, [helper = helper_, scans] {
        return helper->wifiScans(scans);
    });
}

} // namespace opensu::app
