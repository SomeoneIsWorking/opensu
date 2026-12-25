#include "frame_gen/ready_need.hpp"

#include <algorithm>
#include <iterator>

namespace opensu::frame_gen {

void ReadyNeed::add(std::uint64_t sampleNs, std::uint64_t refreshNs) {
    samples_[next_] = sampleNs;
    next_ = (next_ + 1) % samples_.size();
    count_ = std::min(count_ + 1, samples_.size());
    if (count_ < samples_.size()) {
        return;
    }
    if (!need_) {
        need_ = refreshNs;
        sinceChange_ = 0;
    }
    const std::uint64_t slowestNs = slowest();
    if (std::min(sampleNs, slowestNs) + readyHeadroomNs > *need_) {
        need_ = std::min(sampleNs, slowestNs) + readyHeadroomNs;
        sinceChange_ = 0;
        return;
    }
    if (++sinceChange_ < samples_.size()) {
        return;
    }
    const std::uint64_t wanted = std::max(slowestNs + readyHeadroomNs, readyFloorNs);
    if (wanted < *need_) {
        need_ = std::max(wanted, *need_ > readyLowerStepNs ? *need_ - readyLowerStepNs : 0);
    }
    sinceChange_ = 0;
}

std::uint64_t ReadyNeed::needNs(std::uint64_t refreshNs) const noexcept {
    return need_.value_or(refreshNs);
}

void ReadyNeed::reset() noexcept {
    count_ = 0;
    next_ = 0;
    need_.reset();
    sinceChange_ = 0;
}

std::uint64_t ReadyNeed::slowest() const noexcept {
    std::array<std::uint64_t, readyWindow> sorted = samples_;
    std::ranges::sort(sorted);
    const std::uint64_t stallNs = sorted[readyWindow / 2] * stallOverMedian;
    const auto stalled = std::ranges::upper_bound(sorted, stallNs);
    const auto stalls = static_cast<std::size_t>(sorted.end() - stalled);
    return stalls > stallsLeftOut ? sorted.back() : *std::prev(stalled);
}

} // namespace opensu::frame_gen
