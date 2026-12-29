// plugin_login — the client of a plugin that is signed in, for a paired openSU that asks for the
// sign-in: kept by the main loop, asked on the LAN listener's thread.
#pragma once

#include <memory>
#include <mutex>
#include <utility>

#include "plugin/program/client.hpp"

namespace opensu::app {

class PluginLogin {
  public:
    using Client = std::shared_ptr<const plugin::program::Client>;

    /// Keeps `client`, signed in now; null for none.
    void keep(Client client) {
        const std::scoped_lock lock{mutex_};
        client_ = std::move(client);
    }
    /// Null while there is no sign-in to give. Any thread.
    [[nodiscard]] Client client() const {
        const std::scoped_lock lock{mutex_};
        return client_;
    }

  private:
    mutable std::mutex mutex_;
    Client client_;
};

} // namespace opensu::app
