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

    /// `streams` says whether a game streams from or to this device. `helper` is null where there
    /// is none.
    LinkKeeper(host::RootHelper* helper, std::function<bool()> streams);
    ~LinkKeeper();
    LinkKeeper(const LinkKeeper&) = delete;
    LinkKeeper& operator=(const LinkKeeper&) = delete;
    LinkKeeper(LinkKeeper&&) = delete;
    LinkKeeper& operator=(LinkKeeper&&) = delete;

    /// Holds the link or lets it go; each turn of the loop. Never blocks.
    void service(Clock::time_point now);

    /// Whether the player is to be told that Wi-Fi scans can be stopped: `stalls` says that the
    /// stream here lost frames over Wi-Fi, and the helper that stops them is not allowed yet. Once.
    [[nodiscard]] bool asksToHold(bool stalls);

  private:
    [[nodiscard]] bool canHoldScans() const;

    host::RootHelper* helper_;
    std::function<bool()> streams_;
    Clock::time_point lookAt_;
    bool held_{false};
    bool asked_{false};
    /// The scans as last asked for; nothing yet asked, an openSU that died may have left them off.
    std::optional<bool> scans_;
    Clock::time_point askedAt_;
    std::future<std::string> asking_;
};

} // namespace opensu::app
