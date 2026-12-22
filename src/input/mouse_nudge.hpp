// mouse_nudge — relative mouse motion in whole counts, summed from parts of a count, so slow motion
// is not lost to rounding. The gyro and stick mice both count through it.
#pragma once

namespace opensu::input {

/// Mouse motion in counts, right and down positive.
struct MouseNudge {
    int dx{0};
    int dy{0};

    bool operator==(const MouseNudge&) const = default;
};

class NudgeSum {
  public:
    /// Adds `x`, `y` counts.
    void add(double x, double y) noexcept {
        x_ += x;
        y_ += y;
    }
    /// The whole counts summed; the parts stay for the next take.
    [[nodiscard]] MouseNudge take() noexcept;
    /// Drops what is summed.
    void clear() noexcept {
        x_ = 0.0;
        y_ = 0.0;
    }

  private:
    double x_{0.0};
    double y_{0.0};
};

} // namespace opensu::input
