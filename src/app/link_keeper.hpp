// link_keeper — the network link while a game streams from or to this device: the platform's own
// hold
// (`stream::holdLink`), and on Linux no Wi-Fi scans (`host::RootHelper::wifiScans`), which take the
// radio off the stream's channel for seconds whenever the signal is weak. Everything is given back
// when the last stream ends and when openSU closes.
#pragma once

#include <chrono>
#include <functional>
#include <future>
#include <optional>
#include <string>

#include "host/root_helper.hpp"

namespace opensu::app {

class LinkKeeper {
  public:
    using Clock = std::chrono::steady_clock;

    struct Hooks {
        /// Whether a game streams from or to this device.
        std::function<bool()> streams;
        /// Whether Wi-Fi's scans are held then (`Settings::steadyWifi`).
        std::function<bool()> steady;
    };

    /// `helper` is null where there is none.
    LinkKeeper(host::RootHelper* helper, Hooks hooks);
    ~LinkKeeper();
    LinkKeeper(const LinkKeeper&) = delete;
    LinkKeeper& operator=(const LinkKeeper&) = delete;
    LinkKeeper(LinkKeeper&&) = delete;
    LinkKeeper& operator=(LinkKeeper&&) = delete;

    /// Holds the link or lets it go; each turn of the loop. Never blocks.
    void service(Clock::time_point now);

    /// Whether a stream that is over went without the hold for want of this openSU's helper, which
    /// can be installed here.
    [[nodiscard]] bool missedHelper() const;

  private:
    [[nodiscard]] bool canHoldScans() const;

    host::RootHelper* helper_;
    Hooks hooks_;
    Clock::time_point lookAt_;
    bool held_{false};
    bool missed_{false};
    /// The scans as last asked for; nothing yet asked, an openSU that died may have left them off.
    std::optional<bool> scans_;
    Clock::time_point askedAt_;
    std::future<std::string> asking_;
};

} // namespace opensu::app
