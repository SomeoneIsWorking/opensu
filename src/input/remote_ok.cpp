#include "remote_ok.hpp"

#include <utility>

namespace opensu::input {

void RemoteOk::down(Clock::time_point at) noexcept {
    if (!since_) {
        since_ = at;
        told_ = false;
    }
}

void RemoteOk::up(Clock::time_point at) noexcept {
    if (since_ && !told_) {
        said_ = at - *since_ >= holdFor ? Said::More : Said::Press;
    }
    since_.reset();
}

RemoteOk::Said RemoteOk::take(Clock::time_point now) noexcept {
    if (since_ && !told_ && now - *since_ >= holdFor) {
        told_ = true;
        said_ = Said::More;
    }
    return std::exchange(said_, Said::Nothing);
}

} // namespace opensu::input
