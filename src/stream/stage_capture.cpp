#include "stage_capture.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "lucent/log.h"

namespace opensu::stream {
namespace {

/// How often a link to a stage that came back is tried until it opens.
constexpr auto retryEvery = std::chrono::seconds{1};

} // namespace

StageCapture::Subscription::~Subscription() {
    stage_.leave(id_);
}

void StageCapture::Subscription::fit(PictureSize size) {
    stage_.fit(id_, size);
}

StageCapture::StageCapture(std::filesystem::path runtimeDir, display::GameDisplaySource display)
    : StageCapture{[runtimeDir = std::move(runtimeDir)](const display::GameDisplay& stage,
                                                        StageLink::Hand hand) {
                       return StageLink::open(runtimeDir / stage.waylandDisplay, std::move(hand));
                   },
                   std::move(display)} {
}

StageCapture::StageCapture(Opener open, display::GameDisplaySource display)
    : open_{std::move(open)}, display_{std::move(display)} {
}

StageCapture::Subscription StageCapture::subscribe(Subscriber subscriber) {
    dropEnded();
    const std::scoped_lock lock{mutex_};
    const std::uint64_t id = ++nextId_;
    {
        const std::scoped_lock subscribers{subscribersMutex_};
        subscribers_.push_back(Entry{.id = id, .subscriber = std::move(subscriber)});
    }
    if (!link_) {
        try {
            link();
        } catch (...) {
            const std::scoped_lock subscribers{subscribersMutex_};
            std::erase_if(subscribers_, [id](const Entry& entry) {
                return entry.id == id;
            });
            throw;
        }
    }
    return Subscription{*this, id};
}

void StageCapture::link() {
    const display::GameDisplay stage = display_.require();
    std::unique_ptr<StageLink> opened = open_(stage, [this](const StageFrame& frame) {
        hand(frame);
    });
    const PictureSize size = wanted();
    if (size != PictureSize{}) {
        opened->ask(size);
    }
    link_ = std::move(opened);
    run_ = stage.run;
    asked_ = size;
    refused_ = false;
    lucent::info("capture", "the stage's link opens");
}

void StageCapture::dropEnded() {
    const std::optional<display::GameDisplay> stage = display_.now();
    std::unique_ptr<StageLink> ended;
    {
        const std::scoped_lock lock{mutex_};
        if (!link_ || (stage && stage->run == run_)) {
            return;
        }
        ended = std::move(link_);
    }
    // Outside the lock: closing waits for a frame being handed over.
    ended.reset();
    lucent::info("capture", "the stage ended; its link closes");
}

void StageCapture::service() {
    dropEnded();
    const std::scoped_lock lock{mutex_};
    const Clock::time_point now = Clock::now();
    if (link_ || now < nextTry_ || !display_.now()) {
        return;
    }
    {
        const std::scoped_lock subscribers{subscribersMutex_};
        if (subscribers_.empty()) {
            return;
        }
    }
    try {
        link();
    } catch (const std::runtime_error& failure) {
        nextTry_ = now + retryEvery;
        if (!std::exchange(refused_, true)) {
            lucent::warn("capture", "the stage is back, its picture not yet: {}", failure.what());
        }
    }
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
        } else if (const PictureSize size = wanted(); link_ && size != asked_) {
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
    if (!link_ || wantedSize == asked_) {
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
