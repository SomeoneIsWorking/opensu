#include "guest_fit.hpp"

#include <algorithm>
#include <utility>

namespace paintedwall::stream {

namespace {

/// A step must be this far under the rate that arrived to lower it.
constexpr double arrivedMargin = 0.95;

double shareOf(std::size_t part, std::size_t whole) {
    return whole == 0 ? 0.0 : static_cast<double>(part) / static_cast<double>(whole);
}

} // namespace

bool GuestFit::take(Counts totals, bool pyroWave, std::uint64_t nowUs) {
    if (!start_ || nowUs < start_->atUs || start_->pyroWave != pyroWave) {
        start_ = Mark{.atUs = nowUs, .counts = totals, .pyroWave = pyroWave};
        return false;
    }
    if (pyroWave && !pyroWaveGivenUp_ && nowUs - start_->atUs >= pyroWaveArrivalJudgedUs &&
        totals.decoded - start_->counts.decoded >= guestFitLeast &&
        totals.arrivalUs > pyroWaveArrivalLimitUs) {
        arrivalUs_ = totals.arrivalUs;
        missed_ = 0;
        pyroWaveGivenUp_ = true;
        return true;
    }
    if (nowUs - start_->atUs < guestFitWindowUs) {
        return false;
    }
    const std::uint64_t elapsedUs = nowUs - start_->atUs;
    const Counts& from = start_->counts;
    const std::size_t decoded = totals.decoded - from.decoded;
    const std::size_t lost = (totals.dropped - from.dropped) + (totals.late - from.late);
    start_ = Mark{.atUs = nowUs, .counts = totals, .pyroWave = pyroWave};
    if (decoded + lost < guestFitLeast) {
        return false;
    }
    missed_ = shareOf(lost, decoded + lost);
    arrivalUs_ = totals.arrivalUs;
    if (pyroWave && !pyroWaveGivenUp_ &&
        (missed_ > pyroWaveFitLimit || arrivalUs_ > pyroWaveArrivalLimitUs)) {
        pyroWaveGivenUp_ = true;
        return true;
    }
    if (const std::optional<StepDown> before = std::exchange(steppedDown_, std::nullopt);
        before && missed_ > before->missed / 2) {
        step_ = before->from;
        calm_ = 0;
        heldOff_ = holdFor_;
        holdFor_ = std::min(holdFor_ * 2, mostHeldOffWindows);
        return true;
    }
    const bool heldOff = heldOff_ > 0;
    if (heldOff) {
        --heldOff_;
    }
    if (missed_ > behindLimit) {
        calm_ = 0;
        if (heldOff) {
            return false;
        }
        const double arrived =
            static_cast<double>(decoded + lost) * 1e6 / static_cast<double>(elapsedUs);
        std::size_t lower = step_ + 1;
        while (lower < frameRateSteps.size() &&
               frameRateSteps.at(lower) >= arrived * arrivedMargin) {
            ++lower;
        }
        if (lower >= frameRateSteps.size()) {
            return false;
        }
        if (raised_) {
            calmNeeded_ = std::min(calmNeeded_ * 2, mostCleanWindows);
        }
        raised_ = false;
        steppedDown_ = StepDown{.from = step_, .missed = missed_};
        step_ = lower;
        return true;
    }
    if (missed_ >= behindCalm || step_ == 0) {
        calm_ = 0;
        return false;
    }
    if (++calm_ < calmNeeded_) {
        return false;
    }
    calm_ = 0;
    raised_ = true;
    --step_;
    return true;
}

} // namespace paintedwall::stream
