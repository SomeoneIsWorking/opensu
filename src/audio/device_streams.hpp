// device_streams — the audio streams others play on the shell's playback device: live sound and
// looped clips. They follow the device: when the player opens another one, or the same output come
// back, all of them are bound to it and play on. Any thread may add and drop one.
#pragma once

#include <mutex>
#include <vector>

#include <SDL3/SDL_audio.h>

namespace opensu::audio {

class DeviceStreams {
  public:
    /// Binds `stream` to the device bound last and keeps it; false when SDL cannot route it, which
    /// leaves it with its owner, or without a device.
    [[nodiscard]] bool add(SDL_AudioStream* stream);
    /// Lets go of `stream`, which its owner then destroys.
    void drop(SDL_AudioStream* stream);

    /// Moves every stream to `device`; 0 leaves them without one until the next.
    void bind(SDL_AudioDeviceID device);

    [[nodiscard]] bool empty() const;

  private:
    mutable std::mutex mutex_;
    SDL_AudioDeviceID device_{0};
    std::vector<SDL_AudioStream*> streams_;
};

} // namespace opensu::audio
