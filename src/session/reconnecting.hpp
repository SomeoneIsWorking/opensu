// reconnecting — an owner's connection to where games show (its X, Wayland or libei socket), opened
// again once it is lost or the display goes by another name, as when the stage's Gamescope
// restarts. `Connection` is built from the socket's name and a purpose, sets itself up, throws
// std::runtime_error when it cannot, and says when it was `lost()`.
#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "display/game_display.hpp"
#include "lucent/log.h"

namespace opensu::session {

template <typename Connection> class Reconnecting {
  public:
    /// The names of a `GameDisplay` a connection opens.
    using Name = std::string display::GameDisplay::*;

    /// Connects to `display`'s `name`. Throws std::runtime_error when the first connection cannot
    /// be made.
    Reconnecting(display::GameDisplaySource display, Name name, std::string purpose)
        : display_{std::move(display)}, name_{name}, purpose_{std::move(purpose)},
          opened_{display_.require().*name_},
          current_{std::make_unique<Connection>(opened_, purpose_)} {
    }

    /// The connection; a lost one, or one to a name the display no longer has, is opened again
    /// first, at most once a second for a name. It stays as it is while that fails, and nothing is
    /// tried while the display is away.
    [[nodiscard]] Connection& get() {
        const std::optional<display::GameDisplay> display = display_.now();
        if (!display) {
            return *current_;
        }
        const std::string& name = (*display).*name_;
        if (name == opened_ && !current_->lost()) {
            return *current_;
        }
        const auto now = std::chrono::steady_clock::now();
        if (name == tried_ && now < nextTry_) {
            return *current_;
        }
        tried_ = name;
        nextTry_ = now + retryEvery;
        try {
            current_ = std::make_unique<Connection>(name, purpose_);
            opened_ = name;
            lucent::info("session", "the display {} {} is back", name, purpose_);
        } catch (const std::runtime_error& error) {
            lucent::info("session", "the display {} is not back yet: {}", name, error.what());
        }
        return *current_;
    }

    [[nodiscard]] Connection* operator->() {
        return &get();
    }

  private:
    static constexpr auto retryEvery = std::chrono::seconds{1};

    display::GameDisplaySource display_;
    Name name_;
    std::string purpose_;
    /// The name `current_` was opened under.
    std::string opened_;
    std::unique_ptr<Connection> current_;
    /// The name last tried, and when it may be again.
    std::string tried_;
    std::chrono::steady_clock::time_point nextTry_{};
};

} // namespace opensu::session
