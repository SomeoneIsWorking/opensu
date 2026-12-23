#include "pad_calibration_flow.hpp"

#include <format>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string_view>
#include <utility>

namespace opensu::app {
namespace {

std::string_view stepName(PadCalibrationFlow::Step step) {
    switch (step) {
    case PadCalibrationFlow::Step::Sticks:
        return "sticks";
    case PadCalibrationFlow::Step::Triggers:
        return "triggers";
    case PadCalibrationFlow::Step::Both:
        return "both";
    case PadCalibrationFlow::Step::Checked:
        break;
    }
    return "check";
}

constexpr std::string_view rowPrefix = "calibrate:";
constexpr const char* screenId = "pad.check";
constexpr const char* checkGuide =
    "Let go: each dot should rest in the middle. Turn the sticks: the line each draws should "
    "reach the circle all round. Pull the triggers: the bars should fill. The faint marks are what "
    "the pad reads by "
    "itself.";

std::string joined(const std::vector<std::string>& parts) {
    std::string text;
    for (const std::string& part : parts) {
        text += (text.empty() ? "" : ", ") + part;
    }
    return text;
}

/// A direction in degrees from straight right, turning down, in words.
std::string_view compass(float degrees) {
    constexpr std::array<std::string_view, 8> names{"right", "down-right", "down", "down-left",
                                                    "left",  "up-left",    "up",   "up-right"};
    const auto eighth = static_cast<std::size_t>(std::lround(degrees / 45.0f)) % names.size();
    return names[eighth];
}

/// Each stick's weakest direction, once it has been round its edge.
std::string reached(const std::array<gamepad::StickReach, 2>& reach) {
    std::string said;
    constexpr std::array<std::string_view, 2> sticks{"Left stick", "right stick"};
    for (std::size_t stick = 0; stick < reach.size(); ++stick) {
        const std::optional<gamepad::StickReach::Weakest> weakest = reach[stick].weakest();
        said += std::string{stick == 0 ? "" : "; "} + std::string{sticks[stick]};
        said += weakest ? std::format(" reaches {}% at its weakest, {}",
                                      std::lround(std::min(weakest->reach, 1.0f) * 100.0f),
                                      compass(weakest->degrees))
                        : ": turn it round its edge";
    }
    return said;
}

} // namespace

PadCalibrationFlow::PadCalibrationFlow(gpu2d::ui::Navigator& navigator, Preferences& preferences,
                                       gamepad::PadSource& pads, audio::SdlSoundPlayer& sounds,
                                       std::filesystem::path logDir, Say say)
    : navigator_{navigator}, preferences_{preferences}, pads_{pads}, sounds_{sounds},
      logDir_{std::move(logDir)}, say_{std::move(say)} {
    applySaved();
}

void PadCalibrationFlow::applySaved(const gamepad::PadCalibration* measuring) {
    gamepad::PadCalibrations calibrations = preferences_.values().padCalibrations;
    if (measuring != nullptr && shown_) {
        calibrations[shown_->pad.key] = *measuring;
    }
    pads_.setCalibrations(std::move(calibrations));
}

std::vector<ui::SettingsRow> PadCalibrationFlow::rows(const ControllerStatus& pad) const {
    const gamepad::PadCalibrations& saved = preferences_.values().padCalibrations;
    const auto found = saved.find(pad.calibration);
    const bool calibrated = found != saved.end() && !found->second.axes.empty();
    ui::SettingsRow row = ui::makeRow(
        std::string{rowPrefix} + pad.id, ui::RowKind::Action, "Calibrate " + pad.name,
        calibrated ? "Its sticks and triggers as games get them, as measured. Calibrate again there"
                   : "Its sticks and triggers as games get them. Calibrate them there",
        "Open");
    if (calibrated) {
        row.secondary = "Reset";
    }
    return {std::move(row)};
}

bool PadCalibrationFlow::owns(const std::string& id) {
    return id.starts_with(rowPrefix);
}

const ControllerStatus* PadCalibrationFlow::padOf(const std::string& id,
                                                  const std::vector<ControllerStatus>& pads) {
    const auto found = std::ranges::find_if(pads, [&id](const ControllerStatus& pad) {
        return id == std::string{rowPrefix} + pad.id;
    });
    return found == pads.end() ? nullptr : &*found;
}

void PadCalibrationFlow::run(const std::string& id, const std::vector<ControllerStatus>& pads) {
    forgetClosed();
    const ControllerStatus* pad = padOf(id, pads);
    if (pad == nullptr || shown_) {
        return;
    }
    shown_ = Shown{.pad = {pad->id, pad->name, pad->calibration},
                   .step = Step::Checked,
                   .capture = {},
                   .given = {},
                   .before = std::nullopt,
                   .line = "How games get it now",
                   .log = std::make_shared<gamepad::CalibrationLog>(logDir_, pad->name)};
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<PadCheckScreen>(
        screenId, pad->name,
        PadCheckScreen::Hooks{.axes =
                                  [this] {
                                      return shownAxes();
                                  },
                              .card =
                                  [this] {
                                      return shown_ ? card() : PadCheckCard{};
                                  }}));
}

bool PadCalibrationFlow::screenOpen() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    return std::ranges::any_of(open, [](const gpu2d::ui::Screen* screen) {
        return screen->id() == screenId && !screen->closing();
    });
}

void PadCalibrationFlow::forgetClosed() {
    if (!shown_ || screenOpen()) {
        return;
    }
    // Closed from outside (Home, Guide): a measuring that was not done changes nothing.
    const bool wasMeasuring = measuring();
    shown_.reset();
    if (wasMeasuring) {
        applySaved();
    }
}

void PadCalibrationFlow::measure() {
    Shown& now = shown_.value();
    now.step = Step::Sticks;
    now.capture = {};
    now.given = {};
    now.reach = {};
    // Measured from the raw readings, so the preview starts from what the pad reports.
    applySaved(&now.given);
}

PadCheckCard PadCalibrationFlow::card() {
    const Shown& now = shown_.value();
    PadCheckCard shown{.title = "Calibrating " + now.pad.name,
                       .line = {},
                       .guide = {},
                       .reach = now.reach,
                       .reached = now.step == Step::Triggers ? std::string{} : reached(now.reach),
                       .buttons = {PadCheckCard::Button{.id = "pad.calibrate.next",
                                                        .label = "Next",
                                                        .pressed =
                                                            [this] {
                                                                next();
                                                            }}},
                       .back =
                           [this] {
                               close("Calibration cancelled: nothing changed", false);
                           },
                       .leave = "Cancel"};
    switch (now.step) {
    case Step::Sticks:
        shown.line = "1 of 3 · Leave the triggers and turn both sticks round their edges a few "
                     "times, then press Next";
        break;
    case Step::Triggers:
        shown.line = "2 of 3 · Let go of the sticks and pull both triggers all the way a few "
                     "times, then press Next";
        break;
    case Step::Both:
        shown.line = "3 of 3 · Hold both triggers all the way down and turn both sticks round "
                     "their edges, then press Done";
        shown.buttons.front().label = "Done";
        break;
    case Step::Checked:
        shown.title = "Check " + now.pad.name;
        shown.line = now.line;
        shown.guide = checkGuide;
        shown.buttons = {PadCheckCard::Button{.id = "pad.check.keep",
                                              .label = "Keep",
                                              .pressed =
                                                  [this] {
                                                      close({}, false);
                                                  }},
                         PadCheckCard::Button{.id = "pad.check.again",
                                              .label = now.before ? "Calibrate again" : "Calibrate",
                                              .pressed = [this] {
                                                  measure();
                                              }}};
        if (now.before) {
            shown.buttons.push_back(
                PadCheckCard::Button{.id = "pad.check.undo", .label = "Undo", .pressed = [this] {
                                         undo();
                                     }});
        }
        shown.back = [this] {
            close({}, false);
        };
        shown.leave = "Keep";
        break;
    }
    return shown;
}

void PadCalibrationFlow::reset(const std::string& id, const std::vector<ControllerStatus>& pads) {
    const ControllerStatus* pad = padOf(id, pads);
    gamepad::PadCalibrations& saved = preferences_.values().padCalibrations;
    const auto found = pad == nullptr ? saved.end() : saved.find(pad->calibration);
    if (found == saved.end()) {
        return;
    }
    found->second = gamepad::PadCalibration{
        .axes = {}, .gates = {}, .triggerPullX = std::nullopt, .gyroRest = found->second.gyroRest};
    if (!found->second.gyroRest) {
        saved.erase(found);
    }
    preferences_.save();
    applySaved();
    say_(pad->name + " reads as it reports again", false);
}

void PadCalibrationFlow::service(Clock::time_point /*now*/) {
    forgetClosed();
    if (!shown_) {
        return;
    }
    const std::map<std::string, gamepad::PadAxes> axes = pads_.axes();
    const auto found = axes.find(shown_->pad.id);
    if (found != axes.end()) {
        shown_->log->write(stepName(shown_->step), found->second);
        const gamepad::Sticks& sticks = found->second.sticks;
        shown_->reach[0].add(sticks.leftX, sticks.leftY);
        shown_->reach[1].add(sticks.rightX, sticks.rightY);
    }
    if (!measuring()) {
        return;
    }
    if (found == axes.end()) {
        close(shown_->pad.name + " left before it was calibrated", true);
        return;
    }
    const gamepad::RawAxes& raw = found->second.raw;
    gamepad::CalibrationCapture& capture = shown_->capture;
    switch (shown_->step) {
    case Step::Sticks:
        capture.sweep(raw, gamepad::PadPart::Sticks);
        capture.still(raw, gamepad::PadPart::Triggers);
        break;
    case Step::Triggers:
        capture.sweep(raw, gamepad::PadPart::Triggers);
        capture.still(raw, gamepad::PadPart::Sticks);
        break;
    case Step::Both:
        capture.pull(raw);
        break;
    case Step::Checked:
        return;
    }
    gamepad::PadCalibration measured = capture.result();
    if (measured != shown_->given) {
        shown_->given = std::move(measured);
        applySaved(&shown_->given);
    }
}

std::optional<gamepad::PadAxes> PadCalibrationFlow::shownAxes() const {
    if (!shown_) {
        return std::nullopt;
    }
    const std::map<std::string, gamepad::PadAxes> axes = pads_.axes();
    const auto found = axes.find(shown_->pad.id);
    if (found == axes.end()) {
        return std::nullopt;
    }
    return found->second;
}

std::string PadCalibrationFlow::shownReading() const {
    const std::optional<gamepad::PadAxes> axes = shownAxes();
    if (!axes) {
        return {};
    }
    const gamepad::RawAxes& raw = axes->raw;
    return std::format("{} {} {} {} {} {} | {} {} {} {} {} {}", axes->sticks.leftX,
                       axes->sticks.leftY, axes->sticks.rightX, axes->sticks.rightY,
                       axes->leftTrigger, axes->rightTrigger, raw.value[0], raw.value[1],
                       raw.value[3], raw.value[4], raw.value[2], raw.value[5]);
}

void PadCalibrationFlow::next() {
    if (!measuring()) {
        return;
    }
    // input-sound.md 3.4 Navigation: a step on.
    sounds_.play(audio::Effect::Navigation);
    Shown& now = shown_.value();
    now.reach = {};
    switch (now.step) {
    case Step::Sticks:
        now.step = Step::Triggers;
        break;
    case Step::Triggers:
        now.step = Step::Both;
        break;
    case Step::Both:
        finish();
        break;
    case Step::Checked:
        break;
    }
}

void PadCalibrationFlow::finish() {
    Shown& now = shown_.value();
    gamepad::PadCalibration result = now.capture.result();
    const std::vector<std::string> missed = now.capture.missed();
    if (result.axes.empty()) {
        close("Nothing was measured: turn both sticks round their edges and pull both triggers all "
              "the way before pressing Next",
              true);
        return;
    }
    gamepad::PadCalibrations& saved = preferences_.values().padCalibrations;
    std::optional<gamepad::PadCalibration> before;
    if (const auto was = saved.find(now.pad.key); was != saved.end()) {
        before = was->second;
        result.gyroRest = was->second.gyroRest;
    }
    saved[now.pad.key] = result;
    preferences_.save();
    now.log->saved(result);
    applySaved();
    now.before = before;
    now.step = Step::Checked;
    now.reach = {};
    now.line = missed.empty()
                   ? "Calibrated"
                   : "Calibrated, but " + joined(missed) +
                         " didn't reach far enough, so they stay as the pad reports them";
}

void PadCalibrationFlow::undo() {
    const Shown& now = shown_.value();
    const Pad pad = now.pad;
    const std::optional<gamepad::PadCalibration> before = now.before.value_or(std::nullopt);
    gamepad::PadCalibrations& kept = preferences_.values().padCalibrations;
    if (before) {
        kept[pad.key] = *before;
    } else {
        kept.erase(pad.key);
    }
    preferences_.save();
    close({}, false);
    say_(pad.name + (before ? " is back to its last calibration" : " reads as it reports again"),
         false);
}

void PadCalibrationFlow::close(const std::string& why, bool error) {
    if (!shown_) {
        return;
    }
    const bool wasMeasuring = measuring();
    shown_.reset();
    if (wasMeasuring) {
        applySaved();
    }
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto screen = std::ranges::find_if(open, [](const gpu2d::ui::Screen* shown) {
        return shown->id() == screenId && !shown->closing();
    });
    if (screen != open.end()) {
        // input-sound.md 3.4 Close: a panel goes away.
        sounds_.play(audio::Effect::Close);
        navigator_.closeFrom(**screen);
    }
    if (!why.empty()) {
        say_(why, error);
    }
}

} // namespace opensu::app
