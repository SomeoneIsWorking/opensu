#include "live_pacing.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <tuple>

namespace paintedwall::audio {
namespace {

/// Below this the queue has run dry: a rate other than 1 can leave a few samples in the resampler.
constexpr LivePacing::Ms dryBelow{1};
/// How far each arrival moves the smoothed depth toward what it saw.
constexpr double depthWeight = 0.05;
/// The rate's reach either side of 1, reached when the depth is twice the target or empty.
constexpr double rateReach = 0.01;

} // namespace

LivePacing::Arrival LivePacing::arrive(Clock::time_point now, Ms queued) {
    if (lastArrival_) {
        const auto gap = std::chrono::duration_cast<std::chrono::milliseconds>(now - *lastArrival_);
        constexpr long lastBucket = static_cast<long>(std::tuple_size_v<decltype(gaps_)>) - 1;
        ++gaps_[static_cast<std::size_t>(std::clamp<long>(gap.count(), 0, lastBucket))];
        ++gapCount_;
    }
    lastArrival_ = now;
    if (!playing_) {
        return {};
    }
    if (queued > dropPast()) {
        ++dropped_;
        playing_ = false;
        rate_ = 1.0;
        return {.drop = true, .hold = true};
    }
    if (queued < dryBelow) {
        ++dry_;
        target_ = std::min(ceiling, target_ * 1.5);
        playing_ = false;
        rate_ = 1.0;
        return {.hold = true};
    }
    depthMs_ = depthMs_ ? *depthMs_ + depthWeight * (queued.count() - *depthMs_) : queued.count();
    rate_ = std::clamp(1.0 + rateReach * (*depthMs_ - target_.count()) / target_.count(),
                       1.0 - rateReach, 1.0 + rateReach);
    if (now - steadySince_ >= steadyFor) {
        target_ = std::max(floor, target_ - shortenBy);
        steadySince_ = now;
    }
    return {};
}

void LivePacing::started(Clock::time_point now) {
    playing_ = true;
    depthMs_.reset();
    steadySince_ = now;
}

LivePacing::Ms LivePacing::dropPast() const {
    return std::max(Ms{500}, target_ * 4);
}

long LivePacing::gapAt(double fraction) const {
    const auto wanted = static_cast<long>(std::ceil(fraction * static_cast<double>(gapCount_)));
    long seen = 0;
    for (std::size_t ms = 0; ms < gaps_.size(); ++ms) {
        seen += gaps_[ms];
        if (seen >= wanted && seen > 0) {
            return static_cast<long>(ms);
        }
    }
    return 0;
}

std::string LivePacing::summary() const {
    long longest = 0;
    long over50 = 0;
    for (std::size_t ms = 0; ms < gaps_.size(); ++ms) {
        if (gaps_[ms] > 0) {
            longest = static_cast<long>(ms);
        }
        if (ms > 50) {
            over50 += gaps_[ms];
        }
    }
    return std::format(
        "ran dry {} times and dropped {} times, holding {:.0f} ms at the end; {} packets "
        "came p50 {} ms, p99 {} ms, p99.9 {} ms, longest {} ms apart, {} over 50 ms",
        dry_, dropped_, target_.count(), gapCount_ + (lastArrival_ ? 1 : 0), gapAt(0.5),
        gapAt(0.99), gapAt(0.999), longest, over50);
}

} // namespace paintedwall::audio
