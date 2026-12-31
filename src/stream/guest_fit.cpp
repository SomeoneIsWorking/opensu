#include "guest_fit.hpp"

#include <algorithm>
#include <utility>

namespace opensu::stream {

namespace {

/// A step must be this far under the rate that arrived to lower it.
constexpr double arrivedMargin = 0.95;

double shareOf(std::size_t part, std::size_t whole) {
    return whole == 0 ? 0.0 : static_cast<double>(part) / static_cast<double>(whole);
}

} // namespace

void GuestFit::late(Counts totals, std::uint64_t nowUs) {
    arrivalUs_ = totals.arrivalUs;
    missed_ = 0;
    scaleCalm_ = 0;
    if (scaleStep_ + 1 >= pictureScaleSteps.size()) {
        pyroWaveGivenUp_ = true;
        scaleStep_ = 0;
        return;
    }
    if (scaleRaised_) {
        scaleCalmNeeded_ = std::min(scaleCalmNeeded_ * 2, mostCleanWindows);
    }
    scaleRaised_ = false;
    ++scaleStep_;
    start_ = Mark{.atUs = nowUs, .counts = totals, .pyroWave = true};
}

bool GuestFit::take(Counts totals, bool pyroWave, std::uint64_t nowUs) {
    if (!start_ || nowUs < start_->atUs || start_->pyroWave != pyroWave) {
        // The picture's size is judged on PyroWave's decoding, so another codec drops it.
        const bool scaled = !pyroWave && scaleStep_ > 0;
        if (scaled) {
            scaleStep_ = 0;
            scaleCalm_ = 0;
        }
        start_ = Mark{.atUs = nowUs, .counts = totals, .pyroWave = pyroWave};
        return scaled;
    }
    if (pyroWave && !pyroWaveGivenUp_ && nowUs - start_->atUs >= pyroWaveArrivalJudgedUs &&
        totals.decoded - start_->counts.decoded >= guestFitLeast &&
        totals.arrivalUs > pyroWaveArrivalLimitUs) {
        late(totals, nowUs);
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
    if (pyroWave && !pyroWaveGivenUp_ && missed_ > pyroWaveFitLimit) {
        pyroWaveGivenUp_ = true;
        scaleStep_ = 0;
        return true;
    }
    if (pyroWave && !pyroWaveGivenUp_ && arrivalUs_ > pyroWaveArrivalLimitUs) {
        late(totals, nowUs);
        return true;
    }
    if (pyroWave && scaleStep_ > 0) {
        if (arrivalUs_ >= pyroWaveArrivalCalmUs || missed_ >= behindCalm) {
            scaleCalm_ = 0;
        } else if (++scaleCalm_ >= scaleCalmNeeded_) {
            scaleCalm_ = 0;
            scaleRaised_ = true;
            --scaleStep_;
            return true;
        }
    }
    if (priority_ == StreamPriority::Fluidity) {
        // Every frame is kept: the host's rate and picture give way instead.
        steppedDown_.reset();
        burst_.reset();
        calm_ = 0;
        return std::exchange(step_, 0) != 0;
    }
    if (const std::optional<StepDown> before = std::exchange(steppedDown_, std::nullopt);
        before && missed_ > before->missed / 2) {
        step_ = before->from;
        burst_.reset();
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
        held_ = 0;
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
            burst_.reset();
        } else {
            burst_ = Burst{.from = burst_ ? burst_->from : step_};
        }
        raised_ = false;
        steppedDown_ = StepDown{.from = step_, .missed = missed_};
        step_ = lower;
        return true;
    }
    if (raised_ && ++held_ >= calmNeeded_) {
        raised_ = false;
        calmNeeded_ = cleanWindows;
    }
    if (burst_ && missed_ < behindCalm) {
        step_ = burst_->from;
        burst_.reset();
        calm_ = 0;
        raised_ = true;
        held_ = 0;
        return true;
    }
    if (burst_ && --burst_->left <= 0) {
        burst_.reset();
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
    held_ = 0;
    --step_;
    return true;
}

} // namespace opensu::stream
