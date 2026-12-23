#include "stage_capture.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "lucent/log.h"

namespace opensu::stream {

StageCapture::Subscription::~Subscription() {
    stage_.leave(id_);
}

void StageCapture::Subscription::fit(PictureSize size) {
    stage_.fit(id_, size);
}

StageCapture::StageCapture(std::filesystem::path runtimeDir, display::GameDisplaySource display)
    : StageCapture{[runtimeDir = std::move(runtimeDir),
                    display = std::move(display)](StageLink::Hand hand) {
          return StageLink::open(runtimeDir / display.require().waylandDisplay, std::move(hand));
      }} {
}

StageCapture::StageCapture(Opener open) : open_{std::move(open)} {
}

StageCapture::Subscription StageCapture::subscribe(Subscriber subscriber) {
    const std::scoped_lock lock{mutex_};
    const std::uint64_t id = ++nextId_;
    {
        const std::scoped_lock subscribers{subscribersMutex_};
        subscribers_.push_back(Entry{.id = id, .subscriber = std::move(subscriber)});
    }
    if (!link_) {
        try {
            link_ = open_([this](const StageFrame& frame) {
                hand(frame);
            });
        } catch (...) {
            const std::scoped_lock subscribers{subscribersMutex_};
            std::erase_if(subscribers_, [id](const Entry& entry) {
                return entry.id == id;
            });
            throw;
        }
        asked_ = PictureSize{};
        lucent::info("capture", "the stage's link opens");
    }
    return Subscription{*this, id};
}

void StageCapture::leave(std::uint64_t id) noexcept {
    std::unique_ptr<StageLink> closed;
    {
        const std::scoped_lock lock{mutex_};
        bool empty = false;
        {
            const std::scoped_lock subscribers{subscribersMutex_};
            std::erase_if(subscribers_, [id](const Entry& entry) {
                return entry.id == id;
            });
            empty = subscribers_.empty();
        }
        asks_.erase(id);
        if (empty) {
            closed = std::move(link_);
        } else if (const PictureSize size = wanted(); size != asked_) {
            try {
                link_->ask(size);
                asked_ = size;
            } catch (const std::runtime_error& failure) {
                lucent::warn("capture", "cannot give the stage's size back: {}", failure.what());
            }
        }
    }
    if (closed) {
        // Outside the lock: closing waits for a frame being handed over.
        closed.reset();
        lucent::info("capture", "the stage's link closes");
    }
}

void StageCapture::fit(std::uint64_t id, PictureSize size) {
    const std::scoped_lock lock{mutex_};
    asks_[id] = size;
    const PictureSize wantedSize = wanted();
    if (wantedSize == asked_) {
        return;
    }
    link_->ask(wantedSize);
    asked_ = wantedSize;
}

PictureSize StageCapture::wanted() const {
    for (auto ask = asks_.rbegin(); ask != asks_.rend(); ++ask) {
        if (ask->second.width > 0 && ask->second.height > 0) {
            return ask->second;
        }
    }
    return PictureSize{};
}

void StageCapture::hand(const StageFrame& frame) {
    const std::scoped_lock lock{subscribersMutex_};
    for (const Entry& entry : subscribers_) {
        if (entry.subscriber.picture) {
            entry.subscriber.picture(frame.picture, frame.capturedUs);
        }
    }
    for (const Entry& entry : subscribers_) {
        if (entry.subscriber.coded) {
            entry.subscriber.coded(frame.picture, frame.capturedUs);
        }
    }
}

} // namespace opensu::stream
