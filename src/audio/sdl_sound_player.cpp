#include "sdl_sound_player.hpp"

#include <algorithm>
#include <span>
#include <stdexcept>
#include <utility>

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>

#include "lucent/log.h"

namespace opensu::audio {
namespace {

/// The SDL fork's `SDL_HINT_AUDIO_PIPEWIRE_RESTORE_STREAM`; the system's SDL lacks it.
constexpr const char* restoreStreamHint = "SDL_AUDIO_PIPEWIRE_RESTORE_STREAM";

std::size_t slot(Effect effect) {
    return static_cast<std::size_t>(effect);
}

} // namespace

SdlSoundPlayer::~SdlSoundPlayer() {
    for (SDL_AudioStream* stream : streams_) {
        if (stream != nullptr) {
            SDL_DestroyAudioStream(stream);
        }
    }
    if (device_ != 0) {
        SDL_CloseAudioDevice(device_);
    }
    if (audioUp_) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
}

void SdlSoundPlayer::open() {
    if (device_ != 0) {
        return;
    }
    if (!audioUp_) {
        // Settings has the sounds' volume; a desktop's mixer is out of reach here.
        SDL_SetHint(restoreStreamHint, "0");
        audioUp_ = SDL_InitSubSystem(SDL_INIT_AUDIO);
    }
    if (audioUp_) {
        openedFrom_ = wantedDevice();
        device_ = SDL_OpenAudioDevice(openedFrom_, nullptr);
    }
    refused_ = device_ == 0;
    if (refused_) {
        lucent::warn("audio", "no audio device ({}); UI sounds are silent", SDL_GetError());
        return;
    }
    retryAt_.reset();
    retryWait_ = firstRetry;
    lucent::info("audio", "sound plays on {}",
                 openedFrom_ == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK ? "the default device" : wanted_);
    bindStreams();
    others_->bind(device_);
}

SDL_AudioDeviceID SdlSoundPlayer::wantedDevice() const {
    if (wanted_.empty()) {
        return SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    }
    int count = 0;
    SDL_AudioDeviceID* devices = SDL_GetAudioPlaybackDevices(&count);
    SDL_AudioDeviceID found = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    for (const SDL_AudioDeviceID device : std::span{devices, devices + std::max(count, 0)}) {
        const char* name = SDL_GetAudioDeviceName(device);
        if (name != nullptr && wanted_ == name) {
            found = device;
        }
    }
    SDL_free(devices);
    return found;
}

void SdlSoundPlayer::follow(std::string name, Clock::time_point now) {
    const bool renamed = name != wanted_;
    wanted_ = std::move(name);
    if (refused_) {
        if (!retryAt_) {
            retryAt_ = now + retryWait_;
        }
        if (renamed || now >= *retryAt_) {
            retryAt_.reset();
            retryWait_ = std::min(retryWait_ * 2, longestRetry);
            open();
        }
        return;
    }
    if (device_ == 0 || (!renamed && lookAt_ && now < *lookAt_)) {
        return;
    }
    lookAt_ = now + lookEvery;
    if (wantedDevice() != openedFrom_) {
        close();
        open();
    }
}

void SdlSoundPlayer::close() {
    for (SDL_AudioStream*& stream : streams_) {
        SDL_DestroyAudioStream(stream);
        stream = nullptr;
    }
    others_->bind(0);
    SDL_CloseAudioDevice(device_);
    device_ = 0;
}

void SdlSoundPlayer::rest(bool resting) {
    if (resting == resting_) {
        return;
    }
    if (!resting) {
        resting_ = false;
        open();
        lucent::info("audio", "the audio device is open again");
        return;
    }
    if (device_ == 0 || !others_->empty()) {
        return;
    }
    close();
    resting_ = true;
    lucent::info("audio", "the audio device is closed while openSU rests");
}

bool SdlSoundPlayer::quiet() const noexcept {
    return std::ranges::all_of(streams_, [](SDL_AudioStream* stream) {
        return stream == nullptr || SDL_GetAudioStreamAvailable(stream) <= 0;
    });
}

bool SdlSoundPlayer::load(Effect effect, const std::filesystem::path& file) {
    return keep(effect, decodeSound(file));
}

bool SdlSoundPlayer::load(Effect effect, std::string_view bytes, std::string_view name) {
    return keep(effect, decodeSound(bytes, name));
}

bool SdlSoundPlayer::keep(Effect effect, std::optional<SoundClip> clip) {
    if (!clip) {
        return false;
    }
    SDL_AudioStream*& stream = streams_[slot(effect)];
    if (stream != nullptr) {
        SDL_DestroyAudioStream(stream);
        stream = nullptr;
    }
    clips_[slot(effect)] = std::move(*clip);
    bindStreams();
    return true;
}

std::size_t SdlSoundPlayer::loadSet(const std::filesystem::path& sounds, std::string_view set) {
    const std::filesystem::path directory = sounds / set;
    std::size_t count = 0;
    for (const Effect effect : allEffects) {
        if (load(effect, directory / shippedFile(effect))) {
            ++count;
        }
    }
    lucent::info("audio", "{} of {} UI sounds loaded from the {} set in {}", count,
                 allEffects.size(), set, directory.string());
    return count;
}

bool SdlSoundPlayer::loaded(Effect effect) const noexcept {
    return !clips_[slot(effect)].pcm.empty();
}

void SdlSoundPlayer::bindStreams() {
    if (device_ == 0) {
        return;
    }
    for (std::size_t i = 0; i < clips_.size(); ++i) {
        if (clips_[i].pcm.empty() || streams_[i] != nullptr) {
            continue;
        }
        // A null destination spec takes the device's format once bound.
        SDL_AudioStream* stream = SDL_CreateAudioStream(&clips_[i].spec, nullptr);
        if (stream == nullptr || !SDL_BindAudioStream(device_, stream)) {
            lucent::warn("audio", "cannot route a UI sound to the device: {}", SDL_GetError());
            SDL_DestroyAudioStream(stream);
            continue;
        }
        SDL_SetAudioStreamGain(stream, gain());
        streams_[i] = stream;
    }
}

void SdlSoundPlayer::setVolume(int percent) noexcept {
    volume_ = std::clamp(percent, 0, 100);
    for (SDL_AudioStream* stream : streams_) {
        if (stream != nullptr) {
            SDL_SetAudioStreamGain(stream, gain());
        }
    }
}

float SdlSoundPlayer::gain() const noexcept {
    const float share = static_cast<float>(volume_) / 100.0f;
    return share * share;
}

void SdlSoundPlayer::play(Effect effect) noexcept {
    asked_ = asked_ ? prevailing(*asked_, effect) : effect;
    ++askedCount_;
}

bool SdlSoundPlayer::playAsked() {
    if (!asked_) {
        return false;
    }
    const Effect effect = *asked_;
    lucent::debug("audio", "interface sound {} of {} asked", shippedFile(effect), askedCount_);
    asked_.reset();
    askedCount_ = 0;
    SDL_AudioStream* stream = streams_[slot(effect)];
    if (volume_ == 0 || stream == nullptr || !debounce_.admit(effect, Debounce::Clock::now())) {
        return false;
    }
    const SoundClip& clip = clips_[slot(effect)];
    // A replay restarts the sound.
    SDL_ClearAudioStream(stream);
    return SDL_PutAudioStreamData(stream, clip.pcm.data(), static_cast<int>(clip.pcm.size()));
}

std::unique_ptr<LiveSound> SdlSoundPlayer::live(int rate, int channels) {
    if (refused_) {
        open();
    }
    if (device_ == 0) {
        return nullptr;
    }
    try {
        return std::make_unique<LiveSound>(others_, rate, channels);
    } catch (const std::runtime_error& failure) {
        lucent::warn("audio", "{}", failure.what());
        return nullptr;
    }
}

std::unique_ptr<SoundLoop> SdlSoundPlayer::loop(SoundClip clip) {
    if (device_ == 0) {
        return nullptr;
    }
    try {
        return std::make_unique<SoundLoop>(others_, std::move(clip));
    } catch (const std::runtime_error& failure) {
        lucent::warn("audio", "{}", failure.what());
        return nullptr;
    }
}

} // namespace opensu::audio
