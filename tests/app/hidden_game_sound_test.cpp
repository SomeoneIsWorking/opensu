// Where no PipeWire runs, a hidden run's games open no sound device: the test's environment names a
// runtime directory without one.
#include "hidden_game_sound.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

int main() try {
    using opensu::test::expect;
    opensu::app::HiddenGameSound sound{true};
    const std::vector<std::string> environment = sound.environment();
    const auto has = [&environment](const std::string& entry) {
        return std::ranges::find(environment, entry) != environment.end();
    };
    expect(has("SDL_AUDIO_DRIVER=dummy") && has("SDL_AUDIODRIVER=dummy"), "SDL plays into nothing");
    expect(has("ALSA_CONFIG_PATH=/dev/null"), "and ALSA opens no device");
    bool asked = false;
    sound.follow(opensu::app::HiddenGameSound::Clock::now(), [&asked] {
        asked = true;
        return std::vector<opensu::launch::ProcessId>{};
    });
    expect(!asked, "without a sink nothing is moved");
    std::printf("hidden_game_sound: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
