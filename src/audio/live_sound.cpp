#include "live_sound.hpp"

#include <stdexcept>
#include <string>

#include <SDL3/SDL_error.h>

#include "lucent/log.h"

namespace paintedwall::audio {

LiveSound::LiveSound(SDL_AudioDeviceID device, int rate, int channels)
    : rate_{rate}, channels_{channels} {
    const SDL_AudioSpec spec{.format = SDL_AUDIO_F32, .channels = channels, .freq = rate};
    stream_ = SDL_CreateAudioStream(&spec, nullptr);
    if (stream_ == nullptr || !SDL_BindAudioStream(device, stream_)) {
        const std::string reason = SDL_GetError();
        SDL_DestroyAudioStream(stream_);
        throw std::runtime_error{"cannot play live sound: " + reason};
    }
}

LiveSound::~LiveSound() {
    lucent::info("sound", "live sound {}", pacing_.summary());
    SDL_DestroyAudioStream(stream_);
}

LivePacing::Ms LiveSound::lengthOf(std::size_t samples) const {
    return LivePacing::Ms{1000.0 * static_cast<double>(samples) /
                          (static_cast<double>(rate_) * channels_)};
}

void LiveSound::feed(std::span<const float> samples) {
    const LivePacing::Clock::time_point now = LivePacing::Clock::now();
    if (lastPacket_ && now - *lastPacket_ >= pauseLogged) {
        lucent::info(
            "sound", "live sound paused {} ms at {} ms",
            std::chrono::duration_cast<std::chrono::milliseconds>(now - *lastPacket_).count(),
            std::chrono::duration_cast<std::chrono::milliseconds>(*lastPacket_ - opened_).count());
    }
    lastPacket_ = now;
    const int queuedBytes = SDL_GetAudioStreamQueued(stream_);
    const LivePacing::Arrival arrival =
        pacing_.arrive(now, lengthOf(static_cast<std::size_t>(queuedBytes) / sizeof(float)));
    if (arrival.drop) {
        SDL_ClearAudioStream(stream_);
    }
    if (pacing_.playing()) {
        SDL_SetAudioStreamFrequencyRatio(stream_, static_cast<float>(pacing_.rate()));
        SDL_PutAudioStreamData(stream_, samples.data(), static_cast<int>(samples.size_bytes()));
        return;
    }
    held_.insert(held_.end(), samples.begin(), samples.end());
    if (pacing_.releases(lengthOf(held_.size()))) {
        SDL_SetAudioStreamFrequencyRatio(stream_, 1.0F);
        SDL_PutAudioStreamData(stream_, held_.data(),
                               static_cast<int>(std::span<const float>{held_}.size_bytes()));
        held_.clear();
        pacing_.started(now);
    }
}

} // namespace paintedwall::audio
