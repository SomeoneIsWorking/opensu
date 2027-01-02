#include "device_streams.hpp"

#include <SDL3/SDL_error.h>

#include "lucent/log.h"

namespace opensu::audio {

bool DeviceStreams::add(SDL_AudioStream* stream) {
    const std::lock_guard lock{mutex_};
    if (device_ == 0 || !SDL_BindAudioStream(device_, stream)) {
        return false;
    }
    streams_.push_back(stream);
    return true;
}

void DeviceStreams::drop(SDL_AudioStream* stream) {
    const std::lock_guard lock{mutex_};
    std::erase(streams_, stream);
}

void DeviceStreams::bind(SDL_AudioDeviceID device) {
    const std::lock_guard lock{mutex_};
    device_ = device;
    for (SDL_AudioStream* stream : streams_) {
        SDL_UnbindAudioStream(stream);
        if (device != 0 && !SDL_BindAudioStream(device, stream)) {
            lucent::warn("audio", "a sound could not move to the new device: {}", SDL_GetError());
        }
    }
}

bool DeviceStreams::empty() const {
    const std::lock_guard lock{mutex_};
    return streams_.empty();
}

} // namespace opensu::audio
