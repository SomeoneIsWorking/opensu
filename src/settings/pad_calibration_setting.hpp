// pad_calibration_setting — settings.json's `padCalibrations`: each calibrated pad's measured axes,
// by `gamepad::calibrationKey`. Its own library, so opensu-pads reads it without the shell's
// settings and their dependencies; the shell's settings read and write it through the same code.
#pragma once

#include <filesystem>
#include <functional>
#include <string_view>

#include <nlohmann/json_fwd.hpp>

#include "gamepad/pad_calibration.hpp"

namespace opensu::settings {

/// settings.json's key for the pads' calibrations.
inline constexpr std::string_view padCalibrationsKey = "padCalibrations";

/// The calibrations `value` holds: each pad's axes by evdev code, each `[low, rest, high]`, its
/// sticks' reach and its left trigger's pull. What is not one is passed to `rejected` and left out.
[[nodiscard]] gamepad::PadCalibrations
padCalibrationsIn(const nlohmann::json& value,
                  const std::function<void(const nlohmann::json&)>& rejected);

/// `calibrations` as `padCalibrationsIn` reads them.
[[nodiscard]] nlohmann::json padCalibrationsJson(const gamepad::PadCalibrations& calibrations);

/// The calibrations the settings file at `file` holds; none without the file or its key.
[[nodiscard]] gamepad::PadCalibrations readPadCalibrations(const std::filesystem::path& file);

} // namespace opensu::settings
