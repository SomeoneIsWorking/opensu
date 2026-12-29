#include "pad_calibration.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace opensu::gamepad {
namespace {

/// Axes 2 and 5 (`ABS_Z`, `ABS_RZ`) are the triggers; the rest are sticks.
constexpr std::array<bool, 6> isTrigger{false, false, true, false, false, true};
constexpr std::array<const char*, 6> axisNames{
    "left stick across",  "left stick up and down",  "left trigger",
    "right stick across", "right stick up and down", "right trigger"};
/// How far towards each end of its range a stick must be swept to count as measured.
constexpr double sweptEnough = 0.5;
/// And a trigger; a worn one's sensor may stop far short of its range.
constexpr double pulledAtAll = 0.2;
/// The measured ends are brought this far in, so a full push reaches full travel every time.
constexpr double endReach = 0.97;
/// A trigger's full travel ends at this share of where it rests when pulled, so a light pull is a
/// full one and a sensor that weakens still gets there.
constexpr double triggerReach = 0.8;
/// A stick's reach in a direction is the median of its readings within this share of the farthest
/// there: where the stick rests when pushed, not the hardest push of the sweep. A trigger's too.
constexpr float rimShare = 0.9f;
/// And brought in this far, so a push that rests a little short still reaches the circle.
constexpr float stickReach = 0.88f;
constexpr std::size_t leftX = 0;
constexpr std::size_t leftTrigger = 2;
/// Each stick's x and y axes.
constexpr std::array<std::array<std::size_t, 2>, 2> stickAxes{{{0, 1}, {3, 4}}};
constexpr std::array<std::size_t, 2> triggerAxes{leftTrigger, 5};
/// The swept readings kept per stick and trigger: a long sweep at a high report rate.
constexpr std::size_t keptPoints = 1 << 15;
/// A gate needs readings in this share of its directions, the rest filled from their neighbours.
constexpr double gateCovered = 0.75;
/// A direction's reach is kept to this span, so a stray reading cannot make the stick crawl.
constexpr float leastReach = 0.6f;
constexpr float mostReach = 1.4f;
constexpr AxisRange unitStick{-32768, 32767};

float unit(std::int32_t value) {
    return static_cast<float>(value) / static_cast<float>(unitStick.max);
}

std::int32_t along(std::int32_t from, std::int32_t to, double share) {
    return from + static_cast<std::int32_t>(std::lround(share * (static_cast<double>(to) - from)));
}

} // namespace

float gateDirectionOf(float x, float y) noexcept {
    const float turn = std::atan2(y, x) / (2.0f * std::numbers::pi_v<float>);
    const float place = (turn < 0.0f ? turn + 1.0f : turn) * static_cast<float>(gateDirections);
    return place >= static_cast<float>(gateDirections) ? 0.0f : place;
}

std::string calibrationKey(const std::string& name, const std::string& uniq) {
    return uniq.empty() ? name : name + " " + uniq;
}

std::int32_t stickValue(std::int32_t value, const AxisCalibration& axis, AxisRange to) {
    const std::int32_t centre = to.min + (to.max - to.min + 1) / 2;
    if (value >= axis.rest) {
        if (axis.high <= axis.rest) {
            return centre;
        }
        const double share =
            std::min(1.0, static_cast<double>(value - axis.rest) / (axis.high - axis.rest));
        return along(centre, to.max, share);
    }
    if (axis.low >= axis.rest) {
        return centre;
    }
    const double share =
        std::min(1.0, static_cast<double>(axis.rest - value) / (axis.rest - axis.low));
    return along(centre, to.min, share);
}

std::pair<float, float> ontoCircle(float x, float y, const StickGate& gate) {
    const float radius = std::hypot(x, y);
    if (gate.size() != gateDirections || radius <= 0.0f) {
        return {x, y};
    }
    const float place = gateDirectionOf(x, y);
    const auto below = static_cast<std::size_t>(place);
    const float share = place - static_cast<float>(below);
    const float reach = gate[below] + share * (gate[(below + 1) % gateDirections] - gate[below]);
    const float scaled = std::min(radius / reach, 1.0f) / radius;
    return {x * scaled, y * scaled};
}

std::int32_t triggerValue(std::int32_t value, const AxisCalibration& axis, AxisRange to) {
    if (value <= axis.rest || axis.high <= axis.rest) {
        return to.min;
    }
    const double share =
        std::min(1.0, static_cast<double>(value - axis.rest) / (axis.high - axis.rest));
    return along(to.min, to.max, share);
}

void CalibrationCapture::still(const RawAxes& raw, PadPart part) {
    for (std::size_t axis = 0; axis < raw.value.size(); ++axis) {
        if (isTrigger[axis] == (part == PadPart::Triggers)) {
            restSum_[axis] += raw.value[axis];
            ++restCount_[axis];
        }
    }
    range_ = raw.range;
}

void CalibrationCapture::sweep(const RawAxes& raw, PadPart part) {
    for (std::size_t axis = 0; axis < raw.value.size(); ++axis) {
        if (isTrigger[axis] != (part == PadPart::Triggers)) {
            continue;
        }
        const std::int32_t value = raw.value[axis];
        if (!swept_[axis]) {
            start_[axis] = value;
            low_[axis] = value;
            high_[axis] = value;
            swept_[axis] = true;
        }
        low_[axis] = std::min(low_[axis], value);
        high_[axis] = std::max(high_[axis], value);
    }
    range_ = raw.range;
    if (part != PadPart::Sticks) {
        for (std::size_t side = 0; side < triggerAxes.size(); ++side) {
            if (sweptPulls_[side].size() < keptPoints) {
                sweptPulls_[side].push_back(raw.value[triggerAxes[side]]);
            }
        }
        return;
    }
    for (std::size_t stick = 0; stick < stickAxes.size(); ++stick) {
        if (sweptPoints_[stick].size() < keptPoints) {
            sweptPoints_[stick].emplace_back(raw.value[stickAxes[stick][0]],
                                             raw.value[stickAxes[stick][1]]);
        }
    }
}

StickGate CalibrationCapture::measuredGate(std::size_t stick) const {
    const std::optional<AxisCalibration> x = measured(stickAxes[stick][0]);
    const std::optional<AxisCalibration> y = measured(stickAxes[stick][1]);
    if (!x || !y) {
        return {};
    }
    std::array<std::vector<float>, gateDirections> readings;
    for (const auto& [rawX, rawY] : sweptPoints_[stick]) {
        const float atX = unit(stickValue(rawX, *x, unitStick));
        const float atY = unit(stickValue(rawY, *y, unitStick));
        const auto nearest =
            static_cast<std::size_t>(std::lround(gateDirectionOf(atX, atY))) % gateDirections;
        readings[nearest].push_back(std::hypot(atX, atY));
    }
    std::array<float, gateDirections> farthest{};
    for (std::size_t at = 0; at < gateDirections; ++at) {
        std::vector<float>& radii = readings[at];
        if (radii.empty()) {
            continue;
        }
        const float most = *std::ranges::max_element(radii);
        std::erase_if(radii, [most](float radius) {
            return radius < rimShare * most;
        });
        const auto middle = radii.begin() + static_cast<std::ptrdiff_t>(radii.size() / 2);
        std::ranges::nth_element(radii, middle);
        farthest[at] = *middle;
    }
    // Only readings near the edge say where it is.
    std::size_t covered = 0;
    for (float& reach : farthest) {
        reach = reach >= leastReach ? reach : 0.0f;
        covered += reach > 0.0f ? 1 : 0;
    }
    if (static_cast<double>(covered) < gateCovered * static_cast<double>(gateDirections)) {
        return {};
    }
    StickGate gate(gateDirections);
    for (std::size_t at = 0; at < gateDirections; ++at) {
        std::size_t back = 0;
        while (farthest[(at + gateDirections - back) % gateDirections] <= 0.0f) {
            ++back;
        }
        std::size_t ahead = 0;
        while (farthest[(at + ahead) % gateDirections] <= 0.0f) {
            ++ahead;
        }
        const float before = farthest[(at + gateDirections - back) % gateDirections];
        const float after = farthest[(at + ahead) % gateDirections];
        const float reach = back + ahead == 0
                                ? before
                                : before + (after - before) * static_cast<float>(back) /
                                               static_cast<float>(back + ahead);
        gate[at] = std::clamp(reach * stickReach, leastReach, mostReach);
    }
    return gate;
}

void CalibrationCapture::pull(const RawAxes& raw) {
    pullAsked_ = true;
    const std::optional<AxisCalibration> trigger = measured(leftTrigger);
    if (!trigger || raw.value[leftTrigger] < trigger->high) {
        return;
    }
    const std::int32_t x = raw.value[leftX];
    pullLow_ = pulled_ ? std::min(pullLow_, x) : x;
    pullHigh_ = pulled_ ? std::max(pullHigh_, x) : x;
    pulled_ = true;
}

std::int32_t CalibrationCapture::pulledTo(std::size_t axis, std::int32_t rest) const {
    std::vector<std::int32_t> pulls = sweptPulls_[axis == leftTrigger ? 0 : 1];
    const double least = rest + static_cast<double>(rimShare) * (high_[axis] - rest);
    std::erase_if(pulls, [least](std::int32_t value) {
        return value < least;
    });
    if (pulls.empty()) {
        return high_[axis];
    }
    const auto middle = pulls.begin() + static_cast<std::ptrdiff_t>(pulls.size() / 2);
    std::ranges::nth_element(pulls, middle);
    return *middle;
}

std::optional<float> CalibrationCapture::measuredPull() const {
    const std::optional<AxisCalibration> x = measured(leftX);
    if (!x || !pulled_) {
        return std::nullopt;
    }
    // The circles' ends as reached, not brought in, so both are compared alike.
    const double half = (static_cast<double>(high_[leftX]) - low_[leftX]) / 2.0;
    if (half <= 0.0 || (static_cast<double>(pullHigh_) - pullLow_) / 2.0 < sweptEnough * half) {
        return std::nullopt;
    }
    // An end the pull pushes against the axis' limit is cut short; only the other one shifts true.
    const AxisRange range = range_[leftX];
    const double margin = 0.01 * (static_cast<double>(range.max) - range.min);
    const bool lowCut = pullLow_ <= range.min + margin;
    const bool highCut = pullHigh_ >= range.max - margin;
    const double lowShift = static_cast<double>(pullLow_) - low_[leftX];
    const double highShift = static_cast<double>(pullHigh_) - high_[leftX];
    if (lowCut && highCut) {
        return std::nullopt;
    }
    const double shift = lowCut ? highShift : highCut ? lowShift : (lowShift + highShift) / 2.0;
    return static_cast<float>(shift / half);
}

std::optional<AxisCalibration> CalibrationCapture::measured(std::size_t axis) const {
    const AxisRange range = range_[axis];
    if (!swept_[axis] || range.max <= range.min || (isTrigger[axis] && restCount_[axis] == 0)) {
        return std::nullopt;
    }
    const auto rest =
        restCount_[axis] == 0
            ? start_[axis]
            : static_cast<std::int32_t>(std::lround(static_cast<double>(restSum_[axis]) /
                                                    static_cast<double>(restCount_[axis])));
    const double enough = isTrigger[axis] ? pulledAtAll : sweptEnough;
    const auto reached = [rest, enough](std::int32_t end, std::int32_t limit) {
        return std::abs(static_cast<double>(end) - rest) >=
               enough * std::abs(static_cast<double>(limit) - rest);
    };
    if (!reached(high_[axis], range.max)) {
        return std::nullopt;
    }
    if (isTrigger[axis]) {
        return AxisCalibration{rest, rest, along(rest, pulledTo(axis, rest), triggerReach)};
    }
    if (!reached(low_[axis], range.min)) {
        return std::nullopt;
    }
    return AxisCalibration{along(rest, low_[axis], endReach), rest,
                           along(rest, high_[axis], endReach)};
}

PadCalibration CalibrationCapture::result() const {
    PadCalibration calibration;
    for (std::size_t axis = 0; axis < axisNames.size(); ++axis) {
        if (const std::optional<AxisCalibration> found = measured(axis)) {
            calibration.axes[static_cast<std::uint16_t>(axis)] = *found;
        }
    }
    calibration.triggerPullX = measuredPull();
    for (std::size_t stick = 0; stick < stickAxes.size(); ++stick) {
        calibration.gates[stick] = measuredGate(stick);
    }
    return calibration;
}

std::vector<std::string> CalibrationCapture::missed() const {
    std::vector<std::string> names;
    for (std::size_t axis = 0; axis < axisNames.size(); ++axis) {
        if (range_[axis].max > range_[axis].min && !measured(axis)) {
            names.emplace_back(axisNames[axis]);
        }
    }
    if (pullAsked_ && !measuredPull()) {
        names.emplace_back("the left trigger's pull on the left stick");
    }
    return names;
}

} // namespace opensu::gamepad
