#include "hosted_picture.hpp"

#include <utility>

#include "stream/video_codec.hpp"

namespace paintedwall::app {

HostedPicture::HostedPicture(SDL_GPUDevice& device, const std::filesystem::path& stageSocket)
    : picture_{device}, capture_{stream::ScreenCapture::Setup{
                            .gamescopeSocket = stageSocket,
                            .frame = {},
                            .dmabuf =
                                [this](gpu2d::DmabufYcbcr frame, std::uint64_t /*capturedUs*/) {
                                    // The frame it replaces goes back to Gamescope as it is
                                    // dropped.
                                    const std::scoped_lock lock{mutex_};
                                    newest_ = std::move(frame);
                                },
                        }} {
}

std::optional<gpu2d::TextureView> HostedPicture::view() {
    std::optional<gpu2d::DmabufYcbcr> frame;
    {
        const std::scoped_lock lock{mutex_};
        frame = std::exchange(newest_, std::nullopt);
    }
    if (frame) {
        picture_.show(std::move(*frame), stream::rgbFromBt709());
    }
    return picture_.view();
}

} // namespace paintedwall::app
