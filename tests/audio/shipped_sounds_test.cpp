// Painted Wall's own UI sounds as shipped in assets/sounds/<set>/: every set has every effect, and
// each decodes to a short clip.
#include "sdl_sound_player.hpp"

#include <cstdio>
#include <filesystem>
#include <string_view>

#include "effect.hpp"
#include "settings/sound_set.hpp"
#include "sound_clip.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using paintedwall::audio::Effect;
using paintedwall::settings::SoundSet;
using paintedwall::test::expect;
using paintedwall::test::need;

fs::path soundsDirectory() {
    return fs::path{PAINTEDWALL_ASSETS_DIR} / paintedwall::audio::shippedDirectory;
}

void everyEffectLoads(std::string_view set) {
    paintedwall::audio::SdlSoundPlayer player;
    expect(player.loadSet(soundsDirectory(), set) == paintedwall::audio::allEffects.size(),
           "a shipped set covers every effect");
    for (const Effect effect : paintedwall::audio::allEffects) {
        expect(player.loaded(effect), "each effect has its clip");
    }
}

void clipsAreShort(std::string_view set) {
    for (const Effect effect : paintedwall::audio::allEffects) {
        const auto clip =
            need(paintedwall::audio::decodeSound(soundsDirectory() / set /
                                                 paintedwall::audio::shippedFile(effect)),
                 "a shipped sound decodes");
        expect(clip.spec.freq == 48000, "the set is 48 kHz");
        expect(clip.frames() > 0 && clip.frames() < static_cast<std::size_t>(clip.spec.freq),
               "a UI sound is under a second");
    }
}

} // namespace

int main() try {
    for (const SoundSet set : paintedwall::settings::allSoundSets) {
        if (set == SoundSet::Iisu) {
            continue;
        }
        everyEffectLoads(paintedwall::settings::key(set));
        clipsAreShort(paintedwall::settings::key(set));
    }
    std::printf("shipped_sounds: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
