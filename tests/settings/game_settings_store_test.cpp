// The setting layers: the winning layer per key and its source (Libretro's for a runner game),
// clearing back to the layer under it, the game-settings file round trip and damage, the one-time
// move of settings.json's emulator picks, and the per-launch video file.
#include "settings/game_settings_store.hpp"

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <nlohmann/json.hpp>

#include "library/emulator_choice.hpp"
#include "settings/emulator_pick_migration.hpp"
#include "settings/video_settings.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::settings;
using opensu::library::emulatorKey;
using opensu::test::expect;
using Kind = Layer::Kind;

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

void theNearestLayerWins() {
    SettingLayers layers;
    const LayerKeys chrono{"rom:/r/Chrono.smc", "snes", "snes9x-core", true};
    const LayerKeys metroid{"rom:/r/Metroid.sfc", "snes", "snes9x-core", true};
    const LayerKeys kirby{"rom:/r/Kirby.gba", "gba", "mgba-core", true};
    const LayerKeys zelda{"rom:/r/Zelda.nsp", "switch", "ryujinx", false};
    expect(layers.resolve(chrono, "video.aspect", "core") == Resolved{"core", std::nullopt},
           "with nothing kept, the built-in default applies");
    layers.set(Layer{}, "video.aspect", "stretch");
    layers.set(Layer{Kind::System, "snes"}, "video.aspect", "4:3");
    expect(layers.resolve(kirby, "video.aspect", "core").from == Layer{} &&
               layers.resolve(chrono, "video.aspect", "core") ==
                   Resolved{"4:3", Layer{Kind::System, "snes"}},
           "a console's value comes before the one set everywhere");
    layers.set(Layer{Kind::Libretro, {}}, "video.aspect", "pixel");
    layers.set(Layer{Kind::Libretro, {}}, "video.sampling", "bilinear");
    expect(layers.resolve(kirby, "video.aspect", "core").from == Layer{Kind::Libretro, {}} &&
               layers.resolve(chrono, "video.aspect", "core").from == Layer{Kind::System, "snes"} &&
               layers.resolve(zelda, "video.sampling", "nearest").value == "nearest",
           "Libretro's value comes before the global one for a runner game, after its console's, "
           "and never for a game of another emulator");
    layers.clear(Layer{Kind::Libretro, {}}, "video.aspect");
    layers.clear(Layer{Kind::Libretro, {}}, "video.sampling");
    layers.set(Layer{Kind::Emulator, "snes9x-core"}, "video.aspect", "pixel");
    layers.set(Layer{Kind::Game, chrono.game}, "video.aspect", "stretch");
    expect(layers.resolve(chrono, "video.aspect", "core").from == Layer{Kind::Game, chrono.game} &&
               layers.resolve(metroid, "video.aspect", "core") ==
                   Resolved{"pixel", Layer{Kind::Emulator, "snes9x-core"}},
           "a game's own beats its core's, which beats its console's");
    layers.clear(Layer{Kind::Game, chrono.game}, "video.aspect");
    expect(layers.resolve(chrono, "video.aspect", "core").value == "pixel" &&
               !layers.layers().contains(Layer{Kind::Game, chrono.game}),
           "clearing deletes the key, the layer under applies, and an empty layer goes");
    expect(resolveVideo(layers, metroid, {}).aspect == Aspect::Square &&
               resolveVideo(layers, metroid, {}).sampling == Sampling::Nearest,
           "video settings resolve to their typed values, defaults where nothing is kept");
}

void roundTripAndDamage(const fs::path& root) {
    const GameSettingsStore store{root / "rt" / gameSettingsFile};
    expect(store.load() == SettingLayers{}, "a missing file keeps nothing");
    SettingLayers saved;
    saved.set(Layer{}, "video.sampling", "bilinear");
    saved.set(Layer{Kind::System, "snes"}, "video.aspect", "4:3");
    saved.set(Layer{Kind::Libretro, {}}, "video.aspect", "pixel");
    saved.set(Layer{Kind::Emulator, "mgba-core"}, "video.integer", "on");
    saved.set(Layer{Kind::Game, "rom:/r/Chrono.smc"}, emulatorKey, "Snes9x (libretro)");
    std::string error;
    expect(store.save(saved, error) && store.load() == saved, "every layer round trips");
    write(store.file(), R"({"global": {"video.aspect": 3}, "systems": [1],
                           "games": {"g": {"video.aspect": "pixel"}, "h": 7}})");
    SettingLayers damaged;
    damaged.set(Layer{Kind::Game, "g"}, "video.aspect", "pixel");
    expect(store.load() == damaged, "damaged entries are left out, the rest kept");
}

void picksMoveOnce(const fs::path& root) {
    const fs::path settings = root / "mig" / "settings.json";
    const GameSettingsStore store{root / "mig" / gameSettingsFile};
    write(settings, R"j({"iconSize": 12, "emulators": {"rom:/r/a.zip": "FinalBurn Neo (built-in)"},
                        "systemEmulators": {"snes": "Snes9x (built-in)", "gba": "mGBA"},
                        "integrations": {"emulators": true}})j");
    SettingLayers layers;
    layers.set(Layer{Kind::System, "gba"}, emulatorKey, "mGBA (libretro)");
    MovedPicks moved;
    std::string error;
    expect(migrateEmulatorPicks(settings, layers, store, moved, error) && moved.games == 1 &&
               moved.systems == 1,
           "the picks move, a layer's own pick kept");
    expect(store.load() == layers &&
               *layers.at(Layer{Kind::Game, "rom:/r/a.zip"}, emulatorKey) ==
                   "FinalBurn Neo (libretro)" &&
               *layers.at(Layer{Kind::System, "gba"}, emulatorKey) == "mGBA (libretro)",
           "and are saved in the game settings");
    const nlohmann::json left = nlohmann::json::parse(read(settings));
    expect(!left.contains("emulators") && !left.contains("systemEmulators") &&
               left["iconSize"] == 12 && left["integrations"]["emulators"] == true,
           "settings.json loses the old keys alone");
    layers.set(Layer{Kind::Game, "rom:/r/b.zip"}, emulatorKey, "Snes9x (built-in)");
    MovedPicks again;
    expect(migrateEmulatorPicks(settings, layers, store, again, error) && again.games == 0 &&
               again.systems == 0,
           "a second start moves nothing");
    expect(*layers.at(Layer{Kind::Game, "rom:/r/b.zip"}, emulatorKey) == "Snes9x (libretro)",
           "a libretro core kept under its old name is read as its present one");
}

void launchFile() {
    const VideoSettings video{Aspect::FourThree,
                              IntegerScale::Overscale,
                              Sampling::SharpBilinear,
                              Filter::LcdGrid,
                              "/data/shaders/slang/crt/crt-royale.slangp",
                              {},
                              ShaderResolution::Full};
    std::string error;
    expect(parseVideoJson(videoJson(video), error) == video, "the launch file round trips");
    expect(parseVideoJson("{}", error) == VideoSettings{}, "a key it lacks keeps its default");
    VideoSettings shaded;
    shaded.shaderPreset = "crt.slangp";
    shaded.shaderParameters = {{"GAMMA", 2.35F}, {"WARP", -0.5F}};
    expect(parseVideoJson(videoJson(shaded), error) == shaded, "and shader parameters");
    expect(!parseVideoJson(R"({"video.shader.parameters": {"GAMMA": "high"}})", error),
           "a parameter that is no number is refused");
    const std::optional<VideoSettings> sized = parseVideoJson(R"({"touch.size": 150})", error);
    expect(sized && sized->touchSize == 150, "the touch size");
    expect(!parseVideoJson(R"({"touch.size": 400})", error), "a size out of the range is refused");
    const std::optional<VideoSettings> turned = parseVideoJson(R"({"video.rotate": "on"})", error);
    expect(turned && turned->turned, "Rotate screen");
    expect(turned && parseVideoJson(videoJson(*turned), error) == turned, "and it round trips");
    expect(!parseVideoJson(R"({"video.aspect": "wide"})", error) && !error.empty(),
           "a value that is no choice is refused");
    VideoSettings framed;
    framed.landscapeArt =
        FrameArt{.image = "/data/overlays/tv.png", .x = 1, .y = 2, .width = 3, .height = 4};
    expect(parseVideoJson(videoJson(framed), error) == framed, "frame art round trips");
    expect(!parseVideoJson(R"({"video.art.portrait": {"image": "a.png", "picture": [0, 0, 0, 1]}})",
                           error),
           "art with an empty picture rect is refused");
    VideoSettings generating;
    generating.frameGen = FrameGenSettings{.mode = FrameGenMode::Adaptive,
                                           .generator = FrameGenGenerator::OpenSU,
                                           .targetThousandths = 60000,
                                           .maxGenerated = 2,
                                           .toleranceThousandths = 5000};
    expect(parseVideoJson(videoJson(generating), error) == generating,
           OPENSU_DISPLAY_NAME "'s frame generation round trips");
    expect(!parseVideoJson(R"({"framegen": {"mode": "fixed"}})", error),
           "frame generation without its pacing is refused");
}

void frameGenGoesToTheRunner() {
    SettingLayers layers;
    const LayerKeys game{.game = "metroid", .system = "snes", .emulator = "snes9x-core"};
    const Layer own{Kind::Game, "metroid"};
    layers.set(own, "framegen.preset", "adaptive-2");
    const std::optional<FrameGenSettings> lossless = resolveVideo(layers, game, {}).frameGen;
    expect(lossless && lossless->generator == FrameGenGenerator::Lossless,
           "Lossless Scaling's frame generation goes to the runner");
    std::string error;
    const std::optional<VideoSettings> back =
        parseVideoJson(videoJson(resolveVideo(layers, game, {})), error);
    expect(back && back->frameGen == lossless, "and reaches it whole");
    layers.set(own, "framegen.generator", "opensu");
    const std::optional<FrameGenSettings> generated = resolveVideo(layers, game, {}).frameGen;
    expect(generated && generated->mode == FrameGenMode::Adaptive &&
               generated->targetThousandths == 0 && generated->maxGenerated == 1 &&
               generated->generator == FrameGenGenerator::OpenSU,
           OPENSU_DISPLAY_NAME "'s is, with the preset's pacing");
    layers.set(own, "framegen.preset", "off");
    expect(!resolveVideo(layers, game, {}).frameGen, "and off is off");
}

void olderFrameGenPresetsMove() {
    SettingLayers layers;
    const Layer smooth{Kind::Game, "one"};
    const Layer display{Kind::Game, "two"};
    const Layer mode{Kind::Game, "three"};
    layers.set(smooth, "framegen.preset", "smooth-60");
    layers.set(display, "framegen.preset", "display");
    layers.set(mode, "framegen.mode", "fixed");
    expect(moveFrameGenToPresets(layers), "older choices move");
    const auto most = [&layers](const char* game) {
        return resolveFrameGen(layers, LayerKeys{.game = game, .system = {}, .emulator = {}})
            .maxGenerated;
    };
    expect(most("one") == 1 && most("two") == 3, "Smooth 60 to 2x, Match display to 4x");
    expect(resolveFrameGen(layers, LayerKeys{.game = "three", .system = {}, .emulator = {}}).mode ==
               FrameGenMode::Fixed,
           "a mode alone is Custom's");
    expect(!moveFrameGenToPresets(layers), "once");
}

} // namespace

int main() try {
    try {
        const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "game_settings_store"};
        theNearestLayerWins();
        roundTripAndDamage(scratch.path());
        picksMoveOnce(scratch.path());
        launchFile();
        frameGenGoesToTheRunner();
        olderFrameGenPresetsMove();
        std::printf("game_settings_store: all checks passed\n");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
} catch (...) {
    return opensu::test::escaped();
}
