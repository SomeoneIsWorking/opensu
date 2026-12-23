// lan_door — the way to the LAN node for work that outlives a switch of the LAN, as a paired
// openSU's game played from its files there does (`LanDrive`): while LAN is off a call is refused,
// and turning it off stops the calls under way and waits for them. Any thread.
#pragma once

#include <functional>
#include <mutex>
#include <shared_mutex>
#include <stop_token>

#include "lan/lan_node.hpp"

namespace opensu::app {

class LanDoor {
  public:
    using Call = std::function<void(const lan::LanNode& node, const std::stop_token& stop)>;

    /// Has `call` run here with the node, its token stopped by `stop` or by LAN going off; false,
    /// not calling it, while LAN is off.
    bool enter(const std::stop_token& stop, const Call& call);
    /// Lets calls through to `node`, which must outlive the next `close`.
    void open(const lan::LanNode& node);
    /// Refuses calls from now on; returns once none is under way.
    void close();

  private:
    std::shared_mutex mutex_;
    const lan::LanNode* node_{nullptr};
    std::mutex stopMutex_;
    std::stop_source closing_;
};

} // namespace opensu::app
