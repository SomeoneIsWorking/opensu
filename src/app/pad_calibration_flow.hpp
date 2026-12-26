// pad_calibration_flow — Settings › Devices › Controllers' Calibrate row for each pad: one screen
// (`PadCheckScreen`) that shows the pad's sticks and triggers live as games get them, where
// Calibrate measures the pad (`gamepad::CalibrationCapture`) in three steps, the same on every pad,
// each moved on with Next: the sticks round their edges (the triggers' rests measured meanwhile),
// the triggers all the way (the sticks' rests), then both triggers held while both sticks go round
// again, which measures the left trigger's pull on the left stick (the hall-effect correction).
// What is measured so far is handed to the pads as it grows, so the preview shows it taking effect;
// Done saves it in `settings::Settings::padCalibrations` by the pad's `calibrationKey`, and the
// screen offers Keep, Calibrate again and Undo. Each step and the check start a fresh trace of
// how far the sticks reach (`gamepad::StickReach`), drawn on the preview and its weakest named.
// Back while measuring cancels and puts the saved calibrations back. X on a calibrated pad's row
// (Reset) forgets its calibration.
#pragma once

#include <array>
#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "controller_roster.hpp"
#include "gamepad/calibration_log.hpp"
#include "gamepad/pad_calibration.hpp"
#include "gamepad/pad_source.hpp"
#include "gamepad/stick_reach.hpp"
#include "pad_check_screen.hpp"
#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class PadCalibrationFlow {
  public:
    using Clock = std::chrono::steady_clock;
    /// Says how it went: `error` marks a failure.
    using Say = std::function<void(const std::string& text, bool error)>;

    /// Hands the saved calibrations to `pads`; the readings of each check go under `logDir`.
    PadCalibrationFlow(gpu2d::ui::Navigator& navigator, Preferences& preferences,
                       gamepad::PadSource& pads, audio::SdlSoundPlayer& sounds,
                       std::filesystem::path logDir, Say say);

    /// The row for `pad`, which opens the screen.
    [[nodiscard]] std::vector<ui::SettingsRow> rows(const ControllerStatus& pad) const;
    [[nodiscard]] static bool owns(const std::string& id);
    /// Shows the pad of the row `id` as it plays, with Calibrate.
    void run(const std::string& id, const std::vector<ControllerStatus>& pads);
    /// Forgets the calibration of the row `id`'s pad.
    void reset(const std::string& id, const std::vector<ControllerStatus>& pads);
    /// Samples the pad being measured and shows what is measured so far. Main loop, every frame.
    void service(Clock::time_point now);
    [[nodiscard]] bool measuring() const noexcept {
        return shown_ && shown_->step != Step::Checked;
    }
    /// Moves on from the step shown, as its Next does; the last one ends the measuring.
    void next();
    /// The shown pad's sticks and triggers now, as games get them, then as it reads them, in one
    /// line; empty when no pad is shown.
    [[nodiscard]] std::string shownReading() const;

    enum class Step : std::uint8_t { Sticks, Triggers, Both, Checked };

  private:
    /// The pad being measured or checked.
    struct Pad {
        std::string id;
        std::string name;
        std::string key;
    };
    struct Shown {
        Pad pad;
        Step step{Step::Checked};
        gamepad::CalibrationCapture capture;
        /// What was measured so far, as the pads were last given it.
        gamepad::PadCalibration given;
        /// The pad's calibration before this one, for Undo; set once one is saved.
        std::optional<std::optional<gamepad::PadCalibration>> before;
        /// How the calibration went, or what the check shows.
        std::string line;
        /// How far the left and right sticks have played since the step began.
        std::array<gamepad::StickReach, 2> reach{};
        /// Every reading while the screen is open.
        std::shared_ptr<gamepad::CalibrationLog> log;
    };

    [[nodiscard]] static const ControllerStatus* padOf(const std::string& id,
                                                       const std::vector<ControllerStatus>& pads);
    /// What the screen shows now.
    [[nodiscard]] PadCheckCard card();
    /// The shown pad's axes now; nothing when none is shown or it is gone.
    [[nodiscard]] std::optional<gamepad::PadAxes> shownAxes() const;
    /// Whether the screen is still up.
    [[nodiscard]] bool screenOpen() const;
    /// Lets go of a screen something else closed, putting the saved calibrations back if it was
    /// measuring.
    void forgetClosed();
    /// Starts the steps on the screen shown.
    void measure();
    void finish();
    void undo();
    /// Closes the screen; while measuring, puts the saved calibrations back and says `why`.
    void close(const std::string& why, bool error);
    /// The saved calibrations, with `measuring` in place of the pad's while it is measured.
    void applySaved(const gamepad::PadCalibration* measuring = nullptr);

    gpu2d::ui::Navigator& navigator_;
    Preferences& preferences_;
    gamepad::PadSource& pads_;
    audio::SdlSoundPlayer& sounds_;
    std::filesystem::path logDir_;
    Say say_;
    std::optional<Shown> shown_;
};

} // namespace opensu::app
