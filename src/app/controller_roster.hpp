// controller_roster — the pads connected now as Settings › Devices › Controllers lists them: in
// player order (the order they connected in), with the battery each reports and the buttons held
// on each right now, which is the live button test. Reads the pad layer through a function, so
// tests hand it fake pads.
#pragma once

#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "config/config.hpp"
#include "device/battery.hpp"
#include "gamepad/event.hpp"
#include "gamepad/pad_source.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

/// One connected pad.
struct ControllerStatus {
    /// The pad layer's id for it, which button events name as their source.
    std::string id;
    std::string name;
    /// The device's unique id (a Bluetooth pad's address), or empty.
    std::string uniq;
    /// Its saved calibration's key (`gamepad::PadInfo::calibration`).
    std::string calibration;
    gamepad::JoyCons joyCons{gamepad::JoyCons::None};
    /// A handheld's own controls.
    bool builtIn{false};
    /// 1 for the first pad connected.
    std::size_t player{1};
    std::optional<device::BatteryStatus> battery;
    /// The buttons held now, in the order they went down.
    std::vector<gamepad::Button> held;
};

class ControllerRoster {
  public:
    using Clock = std::chrono::steady_clock;

    /// How long a battery reading is kept before the supply is read again.
    static constexpr std::chrono::seconds batteryLife{5};

    struct Sources {
        /// The pads connected now, in connection order.
        std::function<std::vector<gamepad::PadInfo>()> pads;
        /// The battery of this pad.
        std::function<std::optional<device::BatteryStatus>(const gamepad::PadInfo& pad)> battery;
    };

    explicit ControllerRoster(Sources sources) : sources_{std::move(sources)} {
    }

    /// The controllers a test run shows (OPENSU_CONTROLLERS).
    [[nodiscard]] static Sources standIns(std::vector<config::ControllerStandIn> pads);

    /// The presses those of `pads` that are held start with.
    [[nodiscard]] static std::vector<gamepad::Event>
    standInPresses(const std::vector<config::ControllerStandIn>& pads);

    using Held = std::map<std::string, std::vector<gamepad::Button>>;

    /// Notes a button going down or up on a pad.
    void note(const gamepad::Event& event);
    /// The buttons held now, by pad, to watch.
    [[nodiscard]] const observe::Observable<Held>& held() const noexcept {
        return held_;
    }
    /// The pad that pressed a button last (`gamepad::PadInfo::id`); empty before any.
    [[nodiscard]] const std::string& lastPressed() const noexcept {
        return lastPressed_;
    }
    /// The pads now, each with what it holds and its battery as of `now`.
    [[nodiscard]] std::vector<ControllerStatus> controllers(Clock::time_point now);

  private:
    struct Reading {
        std::optional<device::BatteryStatus> battery;
        Clock::time_point at{};
    };

    Sources sources_;
    observe::Observable<Held> held_;
    std::string lastPressed_;
    std::map<std::string, Reading> batteries_;
};

} // namespace opensu::app
