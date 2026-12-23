#include "gyro_calibration.hpp"

#include <algorithm>
#include <map>
#include <string_view>

namespace opensu::app {
namespace {

constexpr std::string_view rowPrefix = "gyro.rest:";

const ControllerStatus* padOf(const std::string& id, const std::vector<ControllerStatus>& pads) {
    const auto found = std::ranges::find_if(pads, [&id](const ControllerStatus& pad) {
        return id == std::string{rowPrefix} + pad.id;
    });
    return found == pads.end() ? nullptr : &*found;
}

} // namespace

bool GyroCalibration::owns(const std::string& id) {
    return id.starts_with(rowPrefix);
}

std::optional<gamepad::GyroRest> GyroCalibration::savedRest(const std::string& key) const {
    const gamepad::PadCalibrations& saved = preferences_.values().padCalibrations;
    const auto found = saved.find(key);
    return found == saved.end() ? std::nullopt : found->second.gyroRest;
}

std::optional<ui::SettingsRow> GyroCalibration::row(const ControllerStatus& pad) const {
    if (!pads_.motions().contains(pad.id)) {
        return std::nullopt;
    }
    const bool measured = savedRest(pad.calibration).has_value();
    ui::SettingsRow row = ui::makeRow(
        std::string{rowPrefix} + pad.id, ui::RowKind::Action, "Calibrate motion",
        measured ? "Its drift at rest is taken off. Measure it again if a gyro pointer drifts"
                 : "For a gyro pointer that drifts while the controller lies still",
        measuring_ && measuring_->id == pad.id ? "Measuring" : "Start");
    if (measured) {
        row.secondary = "Reset";
    }
    return row;
}

void GyroCalibration::run(const std::string& id, const std::vector<ControllerStatus>& pads,
                          Clock::time_point now) {
    const ControllerStatus* pad = padOf(id, pads);
    if (pad == nullptr || measuring_) {
        return;
    }
    measuring_ = Measuring{.id = pad->id,
                           .name = pad->name,
                           .key = pad->calibration,
                           .from = now + settle,
                           .taken = savedRest(pad->calibration).value_or(gamepad::GyroRest{})};
    say_("Put " + pad->name + " down and leave it still for a few seconds", false);
}

void GyroCalibration::save(const std::string& key, const std::optional<gamepad::GyroRest>& rest) {
    gamepad::PadCalibrations& saved = preferences_.values().padCalibrations;
    saved[key].gyroRest = rest;
    if (saved[key] == gamepad::PadCalibration{}) {
        saved.erase(key);
    }
    preferences_.save();
    pads_.setCalibrations(saved);
}

void GyroCalibration::reset(const std::string& id, const std::vector<ControllerStatus>& pads) {
    const ControllerStatus* pad = padOf(id, pads);
    if (pad == nullptr || !savedRest(pad->calibration)) {
        return;
    }
    save(pad->calibration, std::nullopt);
    say_(pad->name + "'s motion reads as it reports again", false);
}

void GyroCalibration::service(Clock::time_point now) {
    if (!measuring_ || now < measuring_->from) {
        return;
    }
    const std::map<std::string, gamepad::Motion> motions = pads_.motions();
    const auto found = motions.find(measuring_->id);
    if (found == motions.end()) {
        say_(measuring_->name + " left before its motion was measured", true);
        measuring_.reset();
        return;
    }
    gamepad::Motion raw = found->second;
    for (std::size_t axis = 0; axis < raw.gyro.size(); ++axis) {
        raw.gyro.at(axis) += measuring_->taken.at(axis);
    }
    measuring_->capture.add(raw);
    if (now < measuring_->from + measure) {
        return;
    }
    const Measuring done = std::move(*measuring_);
    measuring_.reset();
    const std::optional<gamepad::GyroRest> rest = done.capture.result();
    if (!rest) {
        say_(done.name + " moved. Put it down on something still and start again", true);
        return;
    }
    save(done.key, rest);
    say_(done.name + "'s motion is calibrated", false);
}

} // namespace opensu::app
