#include "lan_door.hpp"

namespace opensu::app {

bool LanDoor::enter(const std::stop_token& stop, const Call& call) {
    const std::shared_lock lock{mutex_};
    if (node_ == nullptr) {
        return false;
    }
    std::stop_source either;
    const auto end = [&either] {
        either.request_stop();
    };
    std::stop_token closing;
    {
        const std::lock_guard stopLock{stopMutex_};
        closing = closing_.get_token();
    }
    const std::stop_callback byCaller{stop, end};
    const std::stop_callback byClose{closing, end};
    call(*node_, either.get_token());
    return true;
}

void LanDoor::open(const lan::LanNode& node) {
    const std::unique_lock lock{mutex_};
    const std::lock_guard stopLock{stopMutex_};
    closing_ = std::stop_source{};
    node_ = &node;
}

void LanDoor::close() {
    {
        const std::lock_guard stopLock{stopMutex_};
        closing_.request_stop();
    }
    const std::unique_lock lock{mutex_};
    node_ = nullptr;
}

} // namespace opensu::app
