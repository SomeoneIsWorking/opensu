// pad_service — opensu-pads' work: it holds every controller (`gamepad::EvdevPads` as
// `PadReader::Service`) and keeps its pads calibrated and rumbling as strongly as the settings of
// the user at the seat say, read again when that user or their settings files change.
#pragma once

#include <filesystem>
#include <optional>

#include "gamepad/evdev_pads.hpp"
#include "gamepad/pad_service_lock.hpp"
#include "launch/descriptor.hpp"
#include "seat_user.hpp"

namespace opensu::pad_service {

class PadService {
  public:
    /// Holds the pads in `inputs`, publishing to `directory`; throws when another service runs or
    /// the system cannot be watched.
    PadService(const std::filesystem::path& inputs, const std::filesystem::path& directory);

    /// Serves until SIGTERM or SIGINT, which the caller has blocked in every thread.
    void run(int stopped);

  private:
    /// Watches the seat user's settings folder, or its parent until the folder exists.
    void watchSettings();
    void applySettings();
    /// True when the change read from the watch touches the settings.
    [[nodiscard]] bool settingsChanged();

    gamepad::PadServiceLock lock_;
    SeatUser seat_;
    launch::Descriptor watch_;
    int watched_{-1};
    std::optional<std::filesystem::path> configDir_;
    /// The folder is missing, so `watched_` is its parent.
    bool awaitingFolder_{false};
    gamepad::EvdevPads pads_;
    gamepad::PadCalibrations calibrations_;
    std::optional<int> rumble_;
};

} // namespace opensu::pad_service
