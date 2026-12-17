#include "wifi_session.hpp"

#include <type_traits>
#include <utility>

#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

bool ready(const auto& future) {
    return future.valid() && future.wait_for(std::chrono::seconds{0}) == std::future_status::ready;
}

// NMDeviceStateReason.
constexpr unsigned reasonIpUnavailable = 5;
constexpr unsigned reasonNoSecrets = 7;
constexpr unsigned reasonSupplicantTimeout = 11;
constexpr unsigned reasonDhcpFailed = 17;
constexpr unsigned reasonSsidNotFound = 53;

} // namespace

std::string joinTrouble(unsigned reason) {
    if (reason == reasonNoSecrets) {
        return "It needs the password.";
    }
    if (reason > reasonNoSecrets && reason <= reasonSupplicantTimeout) {
        return "Check the password.";
    }
    if (reason == reasonIpUnavailable || reason == reasonDhcpFailed) {
        return "The network gave it no address.";
    }
    return reason == reasonSsidNotFound ? "It's out of reach." : std::string{};
}

WifiSession::~WifiSession() = default;

std::string WifiSession::joining() const {
    return join_ ? join_->ssid : std::string{};
}

std::optional<device::WifiStatus> WifiSession::status() const {
    if (!available()) {
        return std::nullopt;
    }
    if (state_.link != host::WifiLink::Connected) {
        return device::WifiStatus{};
    }
    return device::WifiStatus{true, state_.signal};
}

void WifiSession::readSoon() noexcept {
    due_ = true;
    scanDue_ = true;
}

bool WifiSession::poll(Clock::time_point now, WifiInterest interest) {
    bool changed = false;
    if (ready(changing_)) {
        Outcome done = changing_.get();
        if (!done.notice.text.empty()) {
            notice_ = std::move(done.notice);
        }
        if (done.join) {
            join_ = std::move(done.join);
            join_->since = now;
        }
        busyWith_.clear();
        state_ = std::move(done.state);
        known_ = true;
        lastRead_ = now;
        changed = true;
        follow(now);
    }
    if (ready(reading_)) {
        host::WifiState next = reading_.get();
        changed = changed || !known_ || next != state_;
        state_ = std::move(next);
        known_ = true;
        const bool wasJoining = join_.has_value();
        follow(now);
        changed = changed || wasJoining != join_.has_value();
    }
    // A join is followed whatever shows, so its outcome is told.
    const bool wanted = interest != WifiInterest::None || join_;
    const auto interval = join_ ? joinInterval : readInterval;
    if (wanted && !reading_.valid() && !changing_.valid() &&
        (due_ || now - lastRead_ >= interval)) {
        const bool scan = interest == WifiInterest::Page && (!known_ || state_.enabled) &&
                          (scanDue_ || now - lastScan_ >= scanInterval);
        due_ = false;
        lastRead_ = now;
        if (scan) {
            scanDue_ = false;
            lastScan_ = now;
        }
        reading_ = std::async(std::launch::async, [backend = backend_, scan] {
            if (scan) {
                // A refusal is NetworkManager's limit on how often it scans; the next one comes.
                static_cast<void>(backend->scan());
            }
            return backend->read();
        });
    }
    return changed;
}

void WifiSession::follow(Clock::time_point now) {
    if (!join_) {
        return;
    }
    const bool onIt = state_.activeSsid == join_->ssid;
    if (state_.link == host::WifiLink::Connected && onIt) {
        notice_ = WifiNotice{"Connected to " + join_->ssid, false};
        join_.reset();
        return;
    }
    if (state_.link == host::WifiLink::Connecting && onIt) {
        join_->started = true;
        return;
    }
    if (state_.reason != 0) {
        join_->reason = state_.reason;
    }
    const bool gaveUp = join_->started || now - join_->since >= joinQuiet;
    if (!gaveUp && now - join_->since < joinLimit) {
        return;
    }
    const Join failed = std::move(*join_);
    join_.reset();
    std::string text = "Couldn't connect to " + failed.ssid + ".";
    if (const std::string why = joinTrouble(failed.reason); !why.empty()) {
        text += " " + why;
    }
    notice_ = WifiNotice{std::move(text), true};
    if (!failed.added.empty()) {
        // The connection made with a wrong password would be tried again and again; take it back.
        static_cast<void>(start("Tidying up", [path = failed.added](host::WifiNetworks& backend) {
            static_cast<void>(backend.forget(path));
            return Outcome{};
        }));
    }
}

std::optional<WifiNotice> WifiSession::takeNotice() {
    return std::exchange(notice_, std::nullopt);
}

template <class Work> std::string WifiSession::start(std::string busy, Work work) {
    if (changing_.valid()) {
        return busyWith_ + " isn't finished yet.";
    }
    if (reading_.valid()) {
        // A read in flight is about to be stale; wait for it, it takes milliseconds.
        reading_.wait();
        reading_ = {};
    }
    busyWith_ = std::move(busy);
    changing_ = std::async(std::launch::async, [backend = backend_, work = std::move(work)] {
        Outcome outcome = work(*backend);
        outcome.state = backend->read();
        return outcome;
    });
    return {};
}

std::string WifiSession::setEnabled(bool enabled) {
    return start(
        enabled ? "Turning Wi-Fi on" : "Turning Wi-Fi off", [enabled](host::WifiNetworks& backend) {
            const std::string refused = backend.setEnabled(enabled);
            Outcome outcome;
            outcome.notice = refused.empty()
                                 ? WifiNotice{enabled ? "Wi-Fi is on" : "Wi-Fi is off", false}
                                 : WifiNotice{ui::sentence(refused), true};
            return outcome;
        });
}

std::string WifiSession::connect(const host::WifiNetwork& network, const std::string& password) {
    if (join_) {
        return "Still connecting to " + join_->ssid + ".";
    }
    return start("Connecting to " + network.ssid, [network = network, password = password](
                                                      host::WifiNetworks& backend) {
        std::string added;
        const std::string refused = backend.connect(network, password, &added);
        Outcome outcome;
        if (!refused.empty()) {
            outcome.notice = WifiNotice{
                "Couldn't connect to " + network.ssid + ". " + ui::sentence(refused), true};
        } else {
            outcome.join = Join{network.ssid, added, {}, false, 0};
        }
        return outcome;
    });
}

std::string WifiSession::disconnect() {
    const std::string ssid = state_.activeSsid;
    return start(ssid.empty() ? std::string{"Disconnecting"} : "Disconnecting from " + ssid,
                 [ssid](host::WifiNetworks& backend) {
                     const std::string refused = backend.disconnect();
                     Outcome outcome;
                     outcome.notice = refused.empty()
                                          ? WifiNotice{ssid.empty() ? std::string{"Disconnected"}
                                                                    : "Disconnected from " + ssid,
                                                       false}
                                          : WifiNotice{ui::sentence(refused), true};
                     return outcome;
                 });
}

std::string WifiSession::forget(const host::WifiNetwork& network) {
    if (network.saved.empty()) {
        return network.ssid + " isn't saved.";
    }
    return start("Forgetting " + network.ssid, [network = network](host::WifiNetworks& backend) {
        std::string refused;
        for (const std::string& path : network.saved) {
            if (std::string why = backend.forget(path); !why.empty() && refused.empty()) {
                refused = std::move(why);
            }
        }
        Outcome outcome;
        outcome.notice = refused.empty()
                             ? WifiNotice{"Forgot " + network.ssid, false}
                             : WifiNotice{network.ssid + ": " + ui::sentence(refused), true};
        return outcome;
    });
}

} // namespace opensu::app
