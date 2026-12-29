// trigger_follow — keeps each calibrated pad's triggers reaching full travel as their sensors
// weaken: when the last game ends, the pulls made in it (`gamepad::followPulls`) move the saved
// calibration. What it remembers between games is a file of its own.
#pragma once

#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <string>

#include "gamepad/pad_calibration.hpp"
#include "gamepad/trigger_pulls.hpp"

namespace opensu::app {

class TriggerFollow {
  public:
    struct Hooks {
        /// The pulls since the last call, by the pad's `calibrationKey`.
        std::function<std::map<std::string, gamepad::TriggerPulls>()> takePulls;
        /// The calibrations as saved.
        std::function<const gamepad::PadCalibrations&()> saved;
        /// Saves and applies them.
        std::function<void(gamepad::PadCalibrations calibrations)> keep;
    };

    TriggerFollow(std::filesystem::path file, Hooks hooks);

    /// `playing` says whether a game runs here. Main loop only.
    void service(bool playing);

  private:
    void gameEnded();
    void save() const;

    std::filesystem::path file_;
    Hooks hooks_;
    /// The left and right trigger of each pad.
    std::map<std::string, std::array<gamepad::FollowedTrigger, 2>> followed_;
    bool playing_{false};
};

} // namespace opensu::app
