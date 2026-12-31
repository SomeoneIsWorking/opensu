// battery_warning — the player is told before the battery is empty (plan 670): a card over the game
// or the interface at 20 % and again at 12 %, and one when it drains though a charger is connected.
// Every paired openSU that is on shows the same, naming this one, since nobody may be at this
// screen.
#pragma once

#include <chrono>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "device/battery.hpp"
#include "lan/wire.hpp"
#include "ui/notice.hpp"

namespace opensu::app {

class BatteryWarning {
  public:
    using Clock = std::chrono::steady_clock;
    using News = lan::wire::BatteryNews;

    /// Below the first the charger is due, below the second the game is to be saved.
    static constexpr int lowPercent{20};
    static constexpr int lastPercent{12};
    /// A charger just connected or taken out settles first.
    static constexpr std::chrono::seconds drainPatience{60};

    /// The last warning stays long enough to be seen by who looks away.
    static constexpr std::chrono::seconds lastHold{20};

    struct Hooks {
        std::function<void(ui::Notice notice)> show;
        /// Takes away what is shown about `subject`.
        std::function<void(const std::string& subject)> drop;
        /// Tells the paired openSUs.
        std::function<void(const News& news)> tellPeers;
    };

    explicit BatteryWarning(Hooks hooks) : hooks_{std::move(hooks)} {
    }

    /// `battery` as it stands, nothing on a machine without one. Main loop only.
    void service(const std::optional<device::BatteryStatus>& battery, Clock::time_point now);
    /// The paired openSU called `device` tells of its battery. Any thread.
    void received(const std::string& device, const News& news);

  private:
    struct Received {
        std::string device;
        News news;
    };

    Hooks hooks_;
    /// The lowest level told since the battery last held more; nothing before the first.
    std::optional<int> toldAt_;
    /// Since when it drains on a charger, and whether that was told since the charger came.
    std::optional<Clock::time_point> drainsSince_;
    bool drainTold_{false};
    std::mutex mutex_;
    std::vector<Received> received_;
};

} // namespace opensu::app
