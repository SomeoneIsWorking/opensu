#include "remote_picture.hpp"

#include <utility>

#include "gpu2d/gpu_error.hpp"
#include "lucent/log.h"
#include "stream/video_codec.hpp"

namespace opensu::app {

RemotePicture::RemotePicture(SDL_GPUDevice& device, bool importing) : device_{&device} {
    if (importing) {
        imported_.emplace(device);
    }
}

bool RemotePicture::show(const stream::GuestVideo::Frame& frame) {
    const stream::Picture& picture = frame.picture;
    if (picture.generated) {
        if (!imported_) {
            lucent::warn("remote", "a generated frame lies in memory this device cannot sample");
            return false;
        }
        try {
            imported_->show(*picture.generated);
        } catch (const gpu2d::GpuError& failure) {
            lucent::warn("remote", "a generated frame cannot be sampled where it was made: {}",
                         failure.what());
            return false;
        }
        texture_.reset();
        showsImported_ = true;
    } else if (picture.imported) {
        if (!imported_) {
            lucent::warn("remote", "frame {} lies in memory this device cannot sample",
                         frame.number);
            return false;
        }
        try {
            imported_->show(*picture.imported, stream::rgbFrom(picture.coding));
        } catch (const gpu2d::GpuError& failure) {
            lucent::warn("remote", "frame {} cannot be sampled where it was decoded: {}",
                         frame.number, failure.what());
            return false;
        }
        texture_.reset();
        showsImported_ = true;
    } else {
        texture_.emplace(*device_, picture.rgba, picture.width, picture.height,
                         gpu2d::Filter::Linear);
        showsImported_ = false;
    }
    width_ = picture.width;
    height_ = picture.height;
    number_ = frame.number;
    fresh_ = true;
    ++revision_;
    return true;
}

void RemotePicture::clear() {
    texture_.reset();
    showsImported_ = false;
    fresh_ = false;
}

std::optional<gpu2d::TextureView> RemotePicture::view() const {
    if (texture_) {
        return texture_->view();
    }
    if (imported_ && showsImported_) {
        return imported_->view();
    }
    return std::nullopt;
}

void RemotePicture::scaleAs(const settings::ScalingSettings& settings,
                            std::optional<bool> runnerNearest) {
    if (runnerNearest) {
        scaling_ = ui::PictureScaling{.filter = *runnerNearest ? gpu2d::Filter::Nearest
                                                               : gpu2d::Filter::Linear};
        return;
    }
    switch (settings.filter) {
    case settings::ScalingFilter::Linear:
        scaling_ = ui::PictureScaling{.filter = gpu2d::Filter::Linear};
        return;
    case settings::ScalingFilter::Nearest:
        scaling_ = ui::PictureScaling{.filter = gpu2d::Filter::Nearest};
        return;
    case settings::ScalingFilter::Integer:
        scaling_ = ui::PictureScaling{.filter = gpu2d::Filter::Nearest, .wholeSteps = true};
        return;
    case settings::ScalingFilter::Fsr:
    case settings::ScalingFilter::Nis:
        scaling_ = ui::PictureScaling{.sharpenStops = settings.sharpenStops()};
        return;
    }
}

display::Placed RemotePicture::placement(display::Size window, int top, int bottom) const {
    if (!texture_ && !showsImported_) {
        return display::Placed{.x = 0, .y = 0, .width = window.width, .height = window.height};
    }
    const float own = static_cast<float>(width_) / static_cast<float>(height_);
    const display::Placed placed =
        display::letterboxBetween(window, top, bottom, shape_ > 0.0F ? shape_ : own);
    return scaling_.wholeSteps ? display::wholeSteps(placed, {.width = width_, .height = height_})
                               : placed;
}

std::optional<std::uint32_t> RemotePicture::takeFresh() {
    if (!std::exchange(fresh_, false)) {
        return std::nullopt;
    }
    return number_;
}

FramePixels RemotePicture::pixels(const std::optional<stream::GuestVideo::Frame>& newest) const {
    if (!newest) {
        return {};
    }
    if (!newest->picture.imported) {
        return FramePixels{.pixels = gpu2d::image::Bitmap{.width = newest->picture.width,
                                                          .height = newest->picture.height,
                                                          .rgba = newest->picture.rgba},
                           .number = newest->number};
    }
    if (!imported_ || !showsImported_) {
        return {};
    }
    return FramePixels{.pixels = imported_->read(), .number = number_};
}

} // namespace opensu::app
