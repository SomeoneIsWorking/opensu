// reconnecting — an owner's connection to a display (X or Wayland), opened again once it is lost,
// as when the stage's Gamescope restarts. `Connection` is built from the display's name and a purpose,
// sets itself up, throws std::runtime_error when it cannot, and says when it was `lost()`.
#pragma once

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "lucent/log.h"

namespace paintedwall::session {

template <typename Connection> class Reconnecting {
  public:
    /// Throws std::runtime_error when the first connection cannot be made.
    Reconnecting(std::string display, std::string purpose)
        : display_{std::move(display)}, purpose_{std::move(purpose)},
          current_{std::make_unique<Connection>(display_, purpose_)} {
    }

    /// The connection; a lost one is opened again first, at most once a second, and stays lost
    /// while that fails.
    [[nodiscard]] Connection& get() {
        const auto now = std::chrono::steady_clock::now();
        if (!current_->lost() || now < nextTry_) {
            return *current_;
        }
        nextTry_ = now + retryEvery;
        try {
            current_ = std::make_unique<Connection>(display_, purpose_);
            lucent::info("session", "the display {} {} is back", display_, purpose_);
        } catch (const std::runtime_error& error) {
            lucent::info("session", "the display {} is not back yet: {}", display_, error.what());
        }
        return *current_;
    }

    [[nodiscard]] Connection* operator->() {
        return &get();
    }

  private:
    static constexpr auto retryEvery = std::chrono::seconds{1};

    std::string display_;
    std::string purpose_;
    std::unique_ptr<Connection> current_;
    std::chrono::steady_clock::time_point nextTry_{};
};

} // namespace paintedwall::session
