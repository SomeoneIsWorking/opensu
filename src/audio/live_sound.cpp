#include "live_sound.hpp"

#include <chrono>
#include <stdexcept>
#include <string>

#include <SDL3/SDL_error.h>

#include "lucent/log.h"

namespace opensu::audio {

LiveSound::LiveSound(std::shared_ptr<DeviceStreams> streams, int rate, int channels)
    : streams_{std::move(streams)}, rate_{rate}, channels_{channels} {
    const SDL_AudioSpec spec{.format = SDL_AUDIO_F32, .channels = channels, .freq = rate};
    stream_ = SDL_CreateAudioStream(&spec, nullptr);
    if (stream_ == nullptr || !streams_->add(stream_)) {
        const std::string reason = SDL_GetError();
        SDL_DestroyAudioStream(stream_);
        throw std::runtime_error{"cannot play live sound: " + reason};
    }
    SDL_AudioSpec played{};
    int periodFrames = 0;
    if (SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(stream_), &played, &periodFrames)) {
        lucent::info("sound", "live sound at {} Hz plays on a device taking {} frames at {} Hz",
                     rate, periodFrames, played.freq);
    }
}

LiveSound::~LiveSound() {
    lucent::info("sound", "live sound {}", pacing_.summary());
    streams_->drop(stream_);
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
    const int queuedBytes = SDL_GetAudioStreamQueued(stream_);
    const LivePacing::Ms queued = lengthOf(static_cast<std::size_t>(queuedBytes) / sizeof(float));
    lucent::debug("soundtrace", "fed {:.1f} ms after the last, {:.1f} ms queued, rate {:.4f}{}",
                  lastPacket_ ? LivePacing::Ms{now - *lastPacket_}.count() : 0.0, queued.count(),
                  pacing_.rate(), pacing_.playing() ? "" : " (filling)");
    lastPacket_ = now;
    const LivePacing::Arrival arrival = pacing_.arrive(now, queued);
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
        pacing_.started();
    }
}

} // namespace opensu::audio
