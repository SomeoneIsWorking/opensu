// pad_calibration — a pad's own measured axes: where each stick axis rests and how far it reaches
// each way, and where each trigger rests and ends, read as the virtual pad's whole ranges. A worn
// or hall-effect stick that rests off centre or stops short of its range plays as a true one.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gyro_rest.hpp"

namespace opensu::gamepad {

/// An absolute axis' range as the device reports it.
struct AxisRange {
    std::int32_t min{};
    std::int32_t max{};

    friend bool operator==(const AxisRange&, const AxisRange&) = default;
};

/// One axis as measured: its two ends and where it rests.
struct AxisCalibration {
    std::int32_t low{};
    std::int32_t rest{};
    std::int32_t high{};

    friend bool operator==(const AxisCalibration&, const AxisCalibration&) = default;
};

/// How many directions a stick's reach is measured in, evenly round from straight right.
inline constexpr std::size_t gateDirections = 32;

/// How far a stick reaches in each of `gateDirections` directions once its axes are mapped, 1 being
/// the circle; empty when not measured. A stick's gate is rarely the shape its two axes imply.
using StickGate = std::vector<float>;

/// Where along the gate's directions (0 to `gateDirections`) the direction of (`x`, `y`) is.
[[nodiscard]] float gateDirectionOf(float x, float y) noexcept;

/// A pad's measured axes, by evdev code (`ABS_X` to `ABS_RZ`); an axis missing reads as reported.
struct PadCalibration {
    std::map<std::uint16_t, AxisCalibration> axes;
    /// The left and right sticks' reach.
    std::array<StickGate, 2> gates;
    /// How far a fully pressed left trigger moves the left stick's x, as a fraction of its half
    /// travel (`HallTerms::triggerPullX`); nothing when not measured.
    std::optional<float> triggerPullX;
    /// How the gyroscope reads at rest, taken off every reading; nothing when not measured.
    std::optional<GyroRest> gyroRest;

    friend bool operator==(const PadCalibration&, const PadCalibration&) = default;
};

/// The calibrated pads, by `calibrationKey`.
using PadCalibrations = std::map<std::string, PadCalibration>;

/// Which pad a calibration is for, across reconnects: its name and unique id.
[[nodiscard]] std::string calibrationKey(const std::string& name, const std::string& uniq);

/// A stick axis' `value` on `to`: its rest is the centre and each end the range's end.
[[nodiscard]] std::int32_t stickValue(std::int32_t value, const AxisCalibration& axis,
                                      AxisRange to);
/// A trigger's `value` on `to`: its rest is `to.min` and its end `to.max`.
[[nodiscard]] std::int32_t triggerValue(std::int32_t value, const AxisCalibration& axis,
                                        AxisRange to);

/// The end a trigger resting at `rest` is given from `readings` of it pulled, at least one: short
/// of where they usually end, so a light pull is a full one.
[[nodiscard]] std::int32_t triggerFull(std::vector<std::int32_t> readings, std::int32_t rest);

/// A stick at (`x`, `y`), each -1 to 1 with its axes mapped, brought onto the circle by `gate`:
/// scaled by its direction's reach and kept inside it. Unchanged for an empty gate.
[[nodiscard]] std::pair<float, float> ontoCircle(float x, float y, const StickGate& gate);

/// The axes a calibration measures, `ABS_X` to `ABS_RZ`, as the pad reads them before any
/// calibration; an axis the pad lacks has an empty range.
struct RawAxes {
    std::array<std::int32_t, 6> value{};
    std::array<AxisRange, 6> range{};

    friend bool operator==(const RawAxes&, const RawAxes&) = default;
};

/// The sticks or the triggers, as a calibration step measures them.
enum class PadPart : std::uint8_t { Sticks, Triggers };

/// Measures a pad from its raw readings: a part's rest while it is left alone, its ends while the
/// sticks go round their edges or the triggers are pulled, and the left stick's circle again while
/// the left trigger is held down, whose shift is the trigger's pull. A stick swept before its rest
/// is measured rests, for now, where it was when its sweep began.
class CalibrationCapture {
  public:
    /// A reading with `part` left alone.
    void still(const RawAxes& raw, PadPart part);
    /// A reading with `part` going to its ends.
    void sweep(const RawAxes& raw, PadPart part);
    /// A reading of the step with the left trigger held; only readings at its full travel count.
    void pull(const RawAxes& raw);
    /// The axes measured; a stick axis not swept at least halfway to each end is left out, a
    /// trigger that barely moved, and the trigger's pull when its circle was not.
    [[nodiscard]] PadCalibration result() const;
    /// The names of what was left out of `result`.
    [[nodiscard]] std::vector<std::string> missed() const;

  private:
    [[nodiscard]] std::optional<AxisCalibration> measured(std::size_t axis) const;
    [[nodiscard]] std::optional<float> measuredPull() const;
    /// Stick `stick`'s reach from its swept readings, over its measured axes.
    [[nodiscard]] StickGate measuredGate(std::size_t stick) const;

    /// Each stick's readings while swept, raw (x, y).
    std::array<std::vector<std::pair<std::int32_t, std::int32_t>>, 2> sweptPoints_;

    /// Each trigger's readings while pulled.
    std::array<std::vector<std::int32_t>, 2> sweptPulls_;

    std::array<std::int64_t, 6> restSum_{};
    std::array<std::size_t, 6> restCount_{};
    /// Where each axis was when its sweep began.
    std::array<std::int32_t, 6> start_{};
    std::array<std::int32_t, 6> low_{};
    std::array<std::int32_t, 6> high_{};
    std::array<AxisRange, 6> range_{};
    std::array<bool, 6> swept_{};
    bool pullAsked_{false};
    std::int32_t pullLow_{};
    std::int32_t pullHigh_{};
    bool pulled_{false};
};

} // namespace opensu::gamepad
