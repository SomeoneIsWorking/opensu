#include "hidden_game_sound.hpp"

#include <exception>

#include "lucent/log.h"

namespace opensu::app {

namespace {

constexpr std::chrono::seconds followEvery{1};

} // namespace

std::vector<std::string> HiddenGameSound::environment() {
    if (!sink_) {
        try {
            sink_ = std::make_unique<stream::GameSound>(stream::GameSound::Setup{
                .sinkName = "opensu-hidden-" + std::to_string(launch::ownProcessId()),
                .samples = {}});
        } catch (const std::exception& failure) {
            lucent::info("sound", "the hidden run's games get no sound device: {}", failure.what());
            // Without its configuration ALSA opens nothing, not even the hardware.
            return {"SDL_AUDIO_DRIVER=dummy", "SDL_AUDIODRIVER=dummy",
                    "PULSE_SERVER=unix:/nonexistent", "PIPEWIRE_REMOTE=/nonexistent",
                    "ALSA_CONFIG_PATH=/dev/null"};
        }
    }
    return sink_->environment();
}

void HiddenGameSound::follow(Clock::time_point now,
                             const std::function<std::vector<launch::ProcessId>()>& processes) {
    if (!sink_ || now - followed_ < followEvery) {
        return;
    }
    followed_ = now;
    sink_->adopt(processes());
}

} // namespace opensu::app
