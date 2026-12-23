#include "pad_calibration_setting.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

#include <nlohmann/json.hpp>

#include "lucent/log.h"

namespace opensu::settings {
namespace {

using json = nlohmann::json;

constexpr const char* triggerPullKey = "triggerPull";
constexpr const char* gyroRestKey = "gyroRest";
/// Each stick's reach, left then right (`gamepad::PadCalibration::gates`).
constexpr std::array<const char*, 2> gateKeys{"leftGate", "rightGate"};

/// One pad's calibration from `axes`; each part that is not one goes to `rejected`.
gamepad::PadCalibration calibrationIn(const json& axes,
                                      const std::function<void(const json&)>& rejected) {
    gamepad::PadCalibration calibration;
    for (const auto& [code, ends] : axes.items()) {
        if (const auto gate = std::ranges::find(gateKeys, code); gate != gateKeys.end()) {
            const bool valid = ends.is_array() && ends.size() == gamepad::gateDirections &&
                               std::ranges::all_of(ends, [](const json& reach) {
                                   return reach.is_number() && reach.get<double>() > 0.0 &&
                                          reach.get<double>() < 2.0;
                               });
            if (valid) {
                calibration.gates[static_cast<std::size_t>(gate - gateKeys.begin())] =
                    ends.get<gamepad::StickGate>();
            } else {
                rejected(ends);
            }
            continue;
        }
        if (code == triggerPullKey) {
            if (ends.is_number() && std::abs(ends.get<double>()) <= 1.0) {
                calibration.triggerPullX = ends.get<float>();
            } else {
                rejected(ends);
            }
            continue;
        }
        const bool three =
            ends.is_array() && ends.size() == 3 && std::ranges::all_of(ends, [](const json& end) {
                return end.is_number_integer();
            });
        if (code == gyroRestKey) {
            if (three) {
                calibration.gyroRest = ends.get<gamepad::GyroRest>();
            } else {
                rejected(ends);
            }
            continue;
        }
        const bool valid = three && code.size() == 1 && code[0] >= '0' && code[0] <= '5';
        if (!valid) {
            rejected(ends);
            continue;
        }
        calibration.axes[static_cast<std::uint16_t>(code[0] - '0')] = gamepad::AxisCalibration{
            ends[0].get<std::int32_t>(), ends[1].get<std::int32_t>(), ends[2].get<std::int32_t>()};
    }
    return calibration;
}

} // namespace

gamepad::PadCalibrations padCalibrationsIn(const json& value,
                                           const std::function<void(const json&)>& rejected) {
    gamepad::PadCalibrations calibrations;
    if (!value.is_object()) {
        rejected(value);
        return calibrations;
    }
    for (const auto& [key, axes] : value.items()) {
        if (!axes.is_object()) {
            rejected(axes);
            continue;
        }
        calibrations[key] = calibrationIn(axes, rejected);
    }
    return calibrations;
}

json padCalibrationsJson(const gamepad::PadCalibrations& calibrations) {
    json pads = json::object();
    for (const auto& [key, calibration] : calibrations) {
        json axes = json::object();
        for (const auto& [code, axis] : calibration.axes) {
            axes[std::to_string(code)] = {axis.low, axis.rest, axis.high};
        }
        if (calibration.triggerPullX) {
            axes[triggerPullKey] = *calibration.triggerPullX;
        }
        if (calibration.gyroRest) {
            axes[gyroRestKey] = *calibration.gyroRest;
        }
        for (std::size_t stick = 0; stick < gateKeys.size(); ++stick) {
            if (!calibration.gates[stick].empty()) {
                axes[gateKeys[stick]] = calibration.gates[stick];
            }
        }
        pads[key] = std::move(axes);
    }
    return pads;
}

gamepad::PadCalibrations readPadCalibrations(const std::filesystem::path& file) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return {};
    }
    const std::string text{std::istreambuf_iterator<char>{in}, {}};
    const json document = json::parse(text, nullptr, false);
    if (!document.is_object()) {
        return {};
    }
    const auto found = document.find(padCalibrationsKey);
    if (found == document.end()) {
        return {};
    }
    return padCalibrationsIn(*found, [&file](const json& value) {
        lucent::warn("settings", "{}: {} {} is not a calibration; that pad reads as it reports",
                     file.string(), padCalibrationsKey, value.dump());
    });
}

} // namespace opensu::settings
