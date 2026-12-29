#include "trigger_follow.hpp"

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <optional>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

using json = nlohmann::json;

/// ABS_Z and ABS_RZ, the triggers' axes in a calibration.
constexpr std::array<std::uint16_t, 2> triggerCodes{2, 5};
constexpr std::array<const char*, 2> triggerNames{"left", "right"};

} // namespace

TriggerFollow::TriggerFollow(std::filesystem::path file, Hooks hooks)
    : file_{std::move(file)}, hooks_{std::move(hooks)} {
    std::ifstream in{file_};
    if (!in) {
        return;
    }
    try {
        const json document = json::parse(in);
        for (const auto& [key, triggers] : document.items()) {
            std::array<gamepad::FollowedTrigger, 2>& kept = followed_[key];
            for (std::size_t side = 0; side < kept.size(); ++side) {
                const json& trigger = triggers.at(triggerNames.at(side));
                kept.at(side) = {.calibrated = trigger.at("calibrated").get<std::int32_t>(),
                                 .followed = trigger.at("followed").get<std::int32_t>(),
                                 .before = std::nullopt};
                if (const auto before = trigger.find("before"); before != trigger.end()) {
                    kept.at(side).before = before->get<std::int32_t>();
                }
            }
        }
    } catch (const json::exception& failure) {
        lucent::warn("gamepad", "{} is not read, the triggers are followed anew: {}",
                     file_.string(), failure.what());
        followed_.clear();
    }
}

void TriggerFollow::service(bool playing) {
    if (playing == std::exchange(playing_, playing)) {
        return;
    }
    if (playing) {
        // Pulls in the menus say nothing of how a game is played.
        static_cast<void>(hooks_.takePulls());
        return;
    }
    gameEnded();
}

void TriggerFollow::gameEnded() {
    gamepad::PadCalibrations calibrations = hooks_.saved();
    bool moved = false;
    bool heard = false;
    for (const auto& [key, pulls] : hooks_.takePulls()) {
        const auto pad = calibrations.find(key);
        if (pad == calibrations.end()) {
            continue;
        }
        for (std::size_t side = 0; side < triggerCodes.size(); ++side) {
            const auto axis = pad->second.axes.find(triggerCodes.at(side));
            if (axis == pad->second.axes.end()) {
                continue;
            }
            gamepad::FollowedTrigger& kept = followed_[key].at(side);
            const gamepad::FollowedTrigger was = kept;
            const std::int32_t full = gamepad::followPulls(kept, axis->second, pulls.at(side));
            heard = heard || kept != was;
            if (full != axis->second.high) {
                lucent::info("gamepad", "{}: the {} trigger is full at {}, was {}, calibrated {}",
                             key, triggerNames.at(side), full, axis->second.high, kept.calibrated);
                axis->second.high = full;
                moved = true;
            }
        }
    }
    if (heard) {
        save();
    }
    if (moved) {
        hooks_.keep(std::move(calibrations));
    }
}

void TriggerFollow::save() const {
    json document = json::object();
    for (const auto& [key, triggers] : followed_) {
        for (std::size_t side = 0; side < triggers.size(); ++side) {
            const gamepad::FollowedTrigger& trigger = triggers.at(side);
            json& out = document[key][triggerNames.at(side)];
            out = {{"calibrated", trigger.calibrated}, {"followed", trigger.followed}};
            if (trigger.before) {
                out["before"] = *trigger.before;
            }
        }
    }
    std::string error;
    if (!fileio::writeWhole(file_, document.dump(2), error)) {
        lucent::warn("gamepad", "how the triggers are pulled is not kept: {}", error);
    }
}

} // namespace opensu::app
