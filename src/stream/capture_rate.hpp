// capture_rate — the frames a second a stream arrives at, from its frames' capture times over the
// last `captureRateWindowUs`, and `RateShortfall`, which says when that rate has fallen short of a
// least rate for long enough to act on, or met it again. Pure state with the time passed in.
#pragma once

#include <deque>
#include <optional>

namespace paintedwall::stream {

inline constexpr double captureRateWindowUs = 2'000'000.0;
/// The span of frames needed before a rate is given.
inline constexpr double captureRateLeastUs = 1'000'000.0;

class CaptureRate {
  public:
    /// Counts a frame captured at `capturedUs`, and gives the rate: 0 until frames span
    /// `captureRateLeastUs`. A frame captured before the last one counted is not counted.
    double take(double capturedUs) {
        if (!captures_.empty() && capturedUs < captures_.back()) {
            return rate_;
        }
        captures_.push_back(capturedUs);
        while (captures_.front() < capturedUs - captureRateWindowUs) {
            captures_.pop_front();
        }
        const double spanUs = captures_.back() - captures_.front();
        rate_ = spanUs < captureRateLeastUs
                    ? 0.0
                    : static_cast<double>(captures_.size() - 1) * 1'000'000.0 / spanUs;
        return rate_;
    }

  private:
    std::deque<double> captures_;
    double rate_{0.0};
};

/// How long a rate stays short before it counts, and stays met before that ends: a session's
/// first burst or a loading screen is not a shortfall, and a short calm does not end one.
inline constexpr double shortfallHeldUs = captureRateWindowUs;
inline constexpr double shortfallCalmUs = 10'000'000.0;

class RateShortfall {
  public:
    enum class Verdict : unsigned char { Holds, FellShort, MetAgain };

    /// Takes the rate at `nowUs` against `least`; a rate of 0 is not known yet. Gives `FellShort`
    /// once it stayed under `least` for `shortfallHeldUs`, `MetAgain` once it then stayed at or
    /// over it for `shortfallCalmUs`, else `Holds`.
    Verdict take(double rate, double least, double nowUs) {
        if (rate <= 0.0) {
            return Verdict::Holds;
        }
        const bool isShort = rate < least;
        if (isShort == short_) {
            since_.reset();
            return Verdict::Holds;
        }
        if (!since_) {
            since_ = nowUs;
        }
        if (nowUs - *since_ < (isShort ? shortfallHeldUs : shortfallCalmUs)) {
            return Verdict::Holds;
        }
        short_ = isShort;
        since_.reset();
        return isShort ? Verdict::FellShort : Verdict::MetAgain;
    }

    [[nodiscard]] bool isShort() const noexcept {
        return short_;
    }

  private:
    bool short_{false};
    /// Since when the rate has been on the other side of `least`.
    std::optional<double> since_;
};

} // namespace paintedwall::stream
