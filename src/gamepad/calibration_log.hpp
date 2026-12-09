// calibration_log — every reading of a pad while its check screen is open, written to a CSV under
// `<state dir>/calibration/`: the time, the step, the raw sticks and triggers and what games get
// from them, and the calibration as saved. The newest `keptLogs` files are kept.
#pragma once

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string_view>

#include "pad_calibration.hpp"
#include "pad_translator.hpp"

namespace paintedwall::gamepad {

inline constexpr std::size_t keptLogs = 10;

class CalibrationLog {
  public:
    /// Starts a log for the pad saved as `key` in `dir`; one that cannot be written logs why once.
    CalibrationLog(const std::filesystem::path& dir, std::string_view key);

    /// One reading, during `step`.
    void write(std::string_view step, const PadAxes& axes);
    /// The calibration as saved.
    void saved(const PadCalibration& calibration);

  private:
    std::ofstream out_;
    std::chrono::steady_clock::time_point start_;
};

} // namespace paintedwall::gamepad
