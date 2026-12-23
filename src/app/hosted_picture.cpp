#include "hosted_picture.hpp"

#include <utility>

#include "gpu2d/gpu_error.hpp"
#include "lucent/log.h"
#include "stream/stream_wire.hpp"
#include "stream/video_codec.hpp"

namespace opensu::app {

HostedPicture::HostedPicture(SDL_GPUDevice& device, stream::StageCapture& stage,
                             std::function<void()> came)
    : picture_{device}, came_{std::move(came)},
      capture_{stage.subscribe(stream::StageCapture::Subscriber{
          .coded = {},
          .picture =
              [this](const gpu2d::ImportedYcbcr& frame, std::uint64_t capturedUs) {
                  // A renegotiation closes Gamescope's descriptors, held or not, and the next
                  // buffer may get their numbers.
                  std::optional<gpu2d::ImportedYcbcr> kept = stream::keepStagePicture(frame, true);
                  {
                      const std::scoped_lock lock{mutex_};
                      ++arrived_;
                      if (!kept) {
                          ++skipped_;
                          return;
                      }
                      pending_.push_back(
                          {std::move(*kept), capturedUs, std::chrono::steady_clock::now()});
                      // One the draws fell behind on goes back to Gamescope.
                      if (pending_.size() > waiting + 1) {
                          pending_.pop_front();
                          ++skipped_;
                      }
                  }
                  came_();
              },
      })} {
}

HostedPicture::~HostedPicture() {
    lucent::info("perf", "stage picture run-end: {} presents drawn", arrivals_.count());
    lucent::perf::log_line("stage frames per present", arrivals_, "frames", "present");
    lucent::perf::log_line("stage frames never drawn", dropped_, "frames", "present");
    lucent::perf::log_line("stage frame age at draw", ageUs_, "us", "frame drawn");
}

std::optional<std::chrono::steady_clock::time_point> HostedPicture::cameAt() const {
    const std::scoped_lock lock{mutex_};
    return pending_.empty() ? std::nullopt : std::optional{pending_.front().cameAt};
}

std::optional<gpu2d::TextureView> HostedPicture::view() const {
    return picture_.view();
}

void HostedPicture::take() {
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
        try {
            picture_.show(std::move(next->frame), stream::rgbFrom(stream::YcbcrCoding{}));
            ageUs_.add(stream::wire::nowMicros() - next->capturedUs);
            ++revision_;
            if (failed_ > 0) {
                lucent::info("stage", "the stage's frames show again after {} that could not",
                             std::exchange(failed_, 0));
            }
        } catch (const gpu2d::GpuError& refused) {
            if (failed_++ == 0) {
                lucent::error("stage", "cannot show a frame of the stage's picture: {}",
                              refused.what());
            }
        }
    }
    if (revision_ > 0) {
        arrivals_.add(arrived);
        dropped_.add(skipped);
    }
}

} // namespace opensu::app
