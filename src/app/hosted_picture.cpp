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
                                    // The frame it replaces goes back to Gamescope as it is
                                    // dropped.
                                    const std::scoped_lock lock{mutex_};
                                    newest_ = std::move(frame);
                                    newestUs_ = capturedUs;
                                    ++arrived_;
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
    std::optional<gpu2d::DmabufYcbcr> frame;
    std::uint64_t arrived = 0;
    {
        const std::scoped_lock lock{mutex_};
        frame = std::exchange(newest_, std::nullopt);
        arrived = std::exchange(arrived_, 0);
        if (frame) {
            shownUs_ = newestUs_;
        }
    }
    if (frame) {
        picture_.show(std::move(*frame), stream::rgbFromBt709());
        ageUs_.add(stream::wire::nowMicros() - shownUs_);
    }
    if (shownUs_ != 0) {
        arrivals_.add(arrived);
        dropped_.add(arrived > 1 ? arrived - 1 : 0);
    }
    return picture_.view();
}

} // namespace paintedwall::app
