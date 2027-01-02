// sdl_sound_player — plays the UI sounds on the default SDL audio device, one audio stream per
// effect so they overlap, and opens live sound (`LiveSound`) on the same device. The files are
// openSU's own set; an effect without a file, or a machine without an audio device, plays
// nothing. A looped clip (`SoundLoop`) plays on the same device. One input makes one sound: what a
// loop pass asks for is held, and `playAsked` plays the one that prevails (`prevailing`). A mute or
// volume a desktop's mixer set on openSU lasts until the device is next opened.
#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <SDL3/SDL_audio.h>

#include "debounce.hpp"
#include "device_streams.hpp"
#include "effect.hpp"
#include "live_sound.hpp"
#include "sound_clip.hpp"
#include "sound_loop.hpp"

namespace opensu::audio {

class SdlSoundPlayer {
  public:
    SdlSoundPlayer() = default;
    ~SdlSoundPlayer();
    SdlSoundPlayer(const SdlSoundPlayer&) = delete;
    SdlSoundPlayer& operator=(const SdlSoundPlayer&) = delete;
    SdlSoundPlayer(SdlSoundPlayer&&) = delete;
    SdlSoundPlayer& operator=(SdlSoundPlayer&&) = delete;

    using Clock = std::chrono::steady_clock;

    /// Opens the default playback device once; without one it logs a warning and stays silent until
    /// `follow` or a live sound opens it.
    /// A hidden shell and the tests never call it.
    void open();

    /// Plays on the device SDL names `name` (`ScreenSink::description`), or the default device for
    /// an empty name or one SDL does not list. Moves there with every sound under way, at once on a
    /// new name, and within `lookEvery` when the output under that name came, went or was made
    /// anew: SDL plays nothing on one that went. A refused device is tried again on a new name,
    /// else after a wait that doubles up to five minutes.
    void follow(std::string name, Clock::time_point now);

    /// Closes the device while `resting` and nothing but the UI sounds uses it (no live sound or
    /// loop lives), so its thread stops; opens it again once not.
    void rest(bool resting);
    /// Whether every effect has been played to its end.
    [[nodiscard]] bool quiet() const noexcept;

    /// Whether the audio device is open.
    [[nodiscard]] bool ready() const noexcept {
        return device_ != 0;
    }

    /// Decodes an effect's WAV or OGG, replacing the one loaded; works without a device. False
    /// when the file is unusable.
    bool load(Effect effect, const std::filesystem::path& file);
    /// The same for a WAV or OGG held in `bytes`, its format by `name`'s extension.
    bool load(Effect effect, std::string_view bytes, std::string_view name);

    /// Decodes every effect's file (`shippedFile`) of openSU's set `set`, a folder of
    /// `sounds`
    /// (`shippedDirectory`); a missing or unusable one is logged and stays silent. How many loaded.
    std::size_t loadSet(const std::filesystem::path& sounds, std::string_view set);

    /// Whether the effect has a decoded clip.
    [[nodiscard]] bool loaded(Effect effect) const noexcept;

    /// How loud every effect and loop plays, 0 to 100 percent of its clip, 0 silent; at once, also
    /// what already plays. Live sound keeps its own.
    void setVolume(int percent) noexcept;
    [[nodiscard]] int volume() const noexcept {
        return volume_;
    }
    /// `setVolume`'s level as SDL's gain, squared so that even steps sound even.
    [[nodiscard]] float gain() const noexcept;

    /// Asks for the effect in this loop pass.
    void play(Effect effect) noexcept;

    /// Plays the effect that prevails among those asked for since the last call, from its start,
    /// unless the volume is 0, silent, without a file or dropped by its debounce. Whether one
    /// started.
    bool playAsked();

    /// A stream of live sound at `rate` with `channels` on the device, which must outlive it;
    /// none without a device, a refused one being tried again first.
    [[nodiscard]] std::unique_ptr<LiveSound> live(int rate, int channels);

    /// `clip` looped on the device, which must outlive it, stopped; none without a device or for
    /// a clip SDL cannot route. Its owner keeps it at `gain()`.
    [[nodiscard]] std::unique_ptr<SoundLoop> loop(SoundClip clip);

  private:
    static constexpr std::chrono::seconds lookEvery{1};
    static constexpr std::chrono::seconds firstRetry{5};
    static constexpr std::chrono::seconds longestRetry{300};

    /// Replaces the effect's clip with `clip`; false, keeping the old one, for none.
    bool keep(Effect effect, std::optional<SoundClip> clip);
    /// Binds a stream for each loaded effect that has none.
    void bindStreams();
    /// Closes the device and its effects' streams; the others' wait for the next.
    void close();
    /// The device `wanted_` names, or the default one.
    [[nodiscard]] SDL_AudioDeviceID wantedDevice() const;

    SDL_AudioDeviceID device_{0};
    /// The name asked for by `follow`, the output opened for it (the default one's id when SDL
    /// lists none of that name), and when to look whether it is still that one.
    std::string wanted_;
    SDL_AudioDeviceID openedFrom_{0};
    std::optional<Clock::time_point> lookAt_;
    bool audioUp_{false};
    /// The last open was refused; when the next is tried (unset until `follow` sees the refusal),
    /// and the wait before the one after.
    bool refused_{false};
    std::optional<Clock::time_point> retryAt_;
    std::chrono::seconds retryWait_{firstRetry};
    /// The device is closed by `rest`.
    bool resting_{false};
    /// The live sounds' and loops' own.
    std::shared_ptr<DeviceStreams> others_{std::make_shared<DeviceStreams>()};
    int volume_{100};
    /// Empty PCM for an effect with no file.
    std::array<SoundClip, allEffects.size()> clips_{};
    std::array<SDL_AudioStream*, allEffects.size()> streams_{};
    Debounce debounce_;
    std::optional<Effect> asked_;
    int askedCount_{0};
};

} // namespace opensu::audio
