#include "pad_rumble.hpp"

#include <cerrno>
#include <cstring>
#include <utility>

#include "rumble_gain.hpp"

#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace opensu::gamepad {

Rumble atStrength(const Rumble& rumble, int percent) noexcept {
    const auto scaled = [gain = rumbleGain(percent)](std::uint16_t magnitude) {
        return static_cast<std::uint16_t>(std::uint32_t{magnitude} *
                                          static_cast<std::uint32_t>(gain) / 0xffffU);
    };
    Rumble out = rumble;
    out.strong = scaled(rumble.strong);
    out.weak = scaled(rumble.weak);
    return out;
}

std::optional<Rumble> RumbleEffects::upload(const ff_effect& effect) {
    effects_[effect.id] = effect;
    if (playing_ != effect.id) {
        return std::nullopt;
    }
    return rumbleOf(effect.id, count_);
}

std::optional<Rumble> RumbleEffects::erase(std::int16_t id) {
    effects_.erase(id);
    if (playing_ != id) {
        return std::nullopt;
    }
    playing_.reset();
    return Rumble{};
}

std::optional<Rumble> RumbleEffects::play(std::int16_t id, std::int32_t count) {
    if (count <= 0) {
        if (playing_ != id) {
            return std::nullopt;
        }
        playing_.reset();
        return Rumble{};
    }
    if (!effects_.contains(id)) {
        return std::nullopt;
    }
    playing_ = id;
    count_ = count;
    return rumbleOf(id, count);
}

Rumble RumbleEffects::rumbleOf(std::int16_t id, std::int32_t count) const {
    const ff_effect& effect = effects_.at(id);
    if (effect.type != FF_RUMBLE) {
        return Rumble{};
    }
    return Rumble{.strong = effect.u.rumble.strong_magnitude,
                  .weak = effect.u.rumble.weak_magnitude,
                  .length = effect.replay.length,
                  .count = count};
}

PadMotors::PadMotors(std::filesystem::path node) : node_{std::move(node)} {
}

PadMotors::PadMotors(int lent) : fd_{lent}, lent_{true} {
}

PadMotors::~PadMotors() {
    if (lent_) {
        // The descriptor outlives these motors: what they play ends with its effect.
        if (effect_ >= 0) {
            ioctl(fd_, EVIOCRMFF, effect_);
        }
        return;
    }
    if (fd_ >= 0) {
        ::close(fd_);
    }
}

std::string PadMotors::play(const Rumble& rumble) {
    if (fd_ < 0) {
        fd_ = ::open(node_.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (fd_ < 0) {
            return std::string{"cannot open it: "} + std::strerror(errno);
        }
    }
    input_event event{};
    event.type = EV_FF;
    if (rumble.stops()) {
        if (effect_ < 0) {
            return {};
        }
        event.code = static_cast<std::uint16_t>(effect_);
        event.value = 0;
    } else {
        ff_effect effect{};
        effect.type = FF_RUMBLE;
        effect.id = effect_;
        effect.u.rumble.strong_magnitude = rumble.strong;
        effect.u.rumble.weak_magnitude = rumble.weak;
        effect.replay.length = rumble.length;
        if (ioctl(fd_, EVIOCSFF, &effect) < 0) {
            return std::string{"it takes no rumble: "} + std::strerror(errno);
        }
        effect_ = effect.id;
        event.code = static_cast<std::uint16_t>(effect_);
        event.value = rumble.count;
    }
    if (::write(fd_, &event, sizeof(event)) != static_cast<ssize_t>(sizeof(event))) {
        return std::string{"cannot play it: "} + std::strerror(errno);
    }
    return {};
}

} // namespace opensu::gamepad
