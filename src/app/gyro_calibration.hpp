// gyro_calibration — Settings › Devices › Controllers' row under a pad with motion sensors that
// measures how its gyroscope reads while it lies still (`gamepad::GyroRestCapture`) and saves it
// with the pad's calibration, which takes it off every reading: the gyro mouse, games and remote
// play. Pressed, it asks for the pad to be put down, waits for the hand to leave, and measures for
// a few seconds.
#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "controller_roster.hpp"
#include "gamepad/gyro_rest.hpp"
#include "gamepad/pad_source.hpp"
#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class GyroCalibration {
  public:
    using Clock = std::chrono::steady_clock;
    /// Says how it went: `error` marks a failure.
    using Say = std::function<void(const std::string& text, bool error)>;

    /// How long the pad has to be put down, and how long it is measured for.
    static constexpr std::chrono::seconds settle{3};
    static constexpr std::chrono::seconds measure{3};

    GyroCalibration(Preferences& preferences, gamepad::PadSource& pads, Say say)
        : preferences_{preferences}, pads_{pads}, say_{std::move(say)} {
    }

    /// The row for `pad`; none for a pad without motion sensors.
    [[nodiscard]] std::optional<ui::SettingsRow> row(const ControllerStatus& pad) const;
    [[nodiscard]] static bool owns(const std::string& id);
    /// Starts measuring the pad of the row `id`.
    void run(const std::string& id, const std::vector<ControllerStatus>& pads,
             Clock::time_point now);
    /// Forgets how the pad of the row `id` rests.
    void reset(const std::string& id, const std::vector<ControllerStatus>& pads);
    /// Reads the pad being measured. Main loop, every frame.
    void service(Clock::time_point now);

  private:
    struct Measuring {
        std::string id;
        std::string name;
        std::string key;
        Clock::time_point from;
        /// What the pad's readings have taken off them already.
        gamepad::GyroRest taken{};
        gamepad::GyroRestCapture capture{};
    };

    void save(const std::string& key, const std::optional<gamepad::GyroRest>& rest);
    [[nodiscard]] std::optional<gamepad::GyroRest> savedRest(const std::string& key) const;

    Preferences& preferences_;
    gamepad::PadSource& pads_;
    Say say_;
    std::optional<Measuring> measuring_;
};

} // namespace opensu::app
