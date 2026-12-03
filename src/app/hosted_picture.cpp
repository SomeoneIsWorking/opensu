#include "hosted_picture.hpp"

#include <utility>

#include "lucent/log.h"
#include "stream/stream_wire.hpp"
#include "stream/video_codec.hpp"

namespace paintedwall::app {

HostedPicture::HostedPicture(SDL_GPUDevice& device, const std::filesystem::path& stageSocket)
    : picture_{device}, capture_{stream::ScreenCapture::Setup{
                            .gamescopeSocket = stageSocket,
                            .frame = {},
                            .dmabuf =
                                [this](gpu2d::DmabufYcbcr frame, std::uint64_t capturedUs) {
                                    const std::scoped_lock lock{mutex_};
                                    pending_.push_back({std::move(frame), capturedUs});
                                    ++arrived_;
                                    // One the draws fell behind on goes back to Gamescope.
                                    if (pending_.size() > waiting + 1) {
                                        pending_.pop_front();
                                        ++skipped_;
                                    }
                                },
                        }} {
}

HostedPicture::~HostedPicture() {
    lucent::info("perf", "stage picture run-end: {} presents drawn", arrivals_.count());
    lucent::perf::log_line("stage frames per present", arrivals_, "frames", "present");
    lucent::perf::log_line("stage frames never drawn", dropped_, "frames", "present");
    lucent::perf::log_line("stage frame age at draw", ageUs_, "us", "frame drawn");
}

std::optional<gpu2d::TextureView> HostedPicture::view() {
    std::optional<Pending> next;
    std::uint64_t arrived = 0;
    std::uint64_t skipped = 0;
    {
        const std::scoped_lock lock{mutex_};
        if (!pending_.empty()) {
            next.emplace(std::move(pending_.front()));
            pending_.pop_front();
        }
        arrived = std::exchange(arrived_, 0);
        skipped = std::exchange(skipped_, 0);
    }
    if (next) {
        picture_.show(std::move(next->frame), stream::rgbFromBt709());
        ageUs_.add(stream::wire::nowMicros() - next->capturedUs);
        drawn_ = true;
    }
    if (drawn_) {
        arrivals_.add(arrived);
        dropped_.add(skipped);
    }
    return picture_.view();
}

} // namespace paintedwall::app
