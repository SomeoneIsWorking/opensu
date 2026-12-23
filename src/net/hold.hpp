// hold — a transfer paused from another thread: its progress callback waits here while it is held.
#pragma once

#include <condition_variable>
#include <mutex>
#include <stop_token>

namespace opensu::net {

class Hold {
  public:
    void set(bool held) {
        {
            const std::lock_guard lock{mutex_};
            held_ = held;
        }
        changed_.notify_all();
    }
    [[nodiscard]] bool held() const {
        const std::lock_guard lock{mutex_};
        return held_;
    }
    /// Waits while held; false once `stop` is requested, as a progress callback cancels.
    [[nodiscard]] bool pass(const std::stop_token& stop) {
        std::unique_lock lock{mutex_};
        changed_.wait(lock, stop, [this] {
            return !held_;
        });
        return !stop.stop_requested();
    }

  private:
    mutable std::mutex mutex_;
    std::condition_variable_any changed_;
    bool held_{false};
};

} // namespace opensu::net
