#include "stage_capture.hpp"

#include <utility>

namespace paintedwall::stream {

StageCapture::Subscription::Subscription(std::unique_ptr<ScreenCapture> capture)
    : capture_{std::move(capture)} {
}

void StageCapture::Subscription::fit(PictureSize size) {
    capture_->fit(size);
}

StageCapture::StageCapture(std::filesystem::path gamescopeSocket)
    : gamescopeSocket_{std::move(gamescopeSocket)} {
}

StageCapture::Subscription StageCapture::subscribe(Subscriber subscriber) {
    return Subscription{std::make_unique<ScreenCapture>(
        ScreenCapture::Setup{.gamescopeSocket = gamescopeSocket_,
                             .frame = std::move(subscriber.frame),
                             .dmabuf = std::move(subscriber.picture)})};
}

} // namespace paintedwall::stream
