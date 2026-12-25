// Frame generation and scaling through their one owner, against a recording output: each part
// follows its own game, writes only what changed, a value change reaches the game at once except a
// resolution, and with no game Gamescope's defaults come back. The running game follows the
// screen the player is on. A changed screen reaches the stage and the next game, not the running
// one. A remote game's stream rate resolves from its layers.
#include "game_presentation.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "display/output.hpp"
#include "settings/framegen_settings.hpp"
#include "settings/game_settings_store.hpp"
#include "settings/scaling_settings.hpp"
#include "settings/setting_schema.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

/// Every write, in order: `generate`, `stop`, `output WxH@HZ`, `resize WxH`,
/// `upscale <filter> <sharpness>`.
class RecordingOutput final : public app::PresentationOutput {
  public:
    explicit RecordingOutput(std::vector<std::string>& writes) : writes_{writes} {
    }

    void generate(const app::FrameGenRequest& request) override {
        writes_.push_back("generate " + request.dll.string());
    }
    void stopGenerating() override {
        writes_.emplace_back("stop");
    }
    void setOutput(const display::Output& output) override {
        writes_.push_back("output " + std::to_string(output.width) + "x" +
                          std::to_string(output.height) + "@" + std::to_string(output.refreshHz));
    }
    void resize(settings::ScreenSize size) override {
        writes_.push_back("resize " + std::to_string(size.width) + "x" +
                          std::to_string(size.height));
    }
    void upscale(const app::Upscale& upscale) override {
        writes_.push_back(
            "upscale " +
            std::string{
                settings::scalingFilterChoices[static_cast<std::size_t>(upscale.filter)].key} +
            " " + std::to_string(upscale.sharpness));
    }
    void keepWindowSizes(bool keep) override {
        writes_.emplace_back(keep ? "windows keep their size" : "windows fill");
    }
    void service() override {
    }

  private:
    std::vector<std::string>& writes_;
};

library::Game gameNamed(const std::string& id) {
    library::Game game;
    game.id = id;
    game.title = id;
    return game;
}

void followsAndWritesChangesOnly(const fs::path& root) {
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "game-settings.json"},
                                   root / "settings.json", [](const std::string&) {
                                   }};
    settings::SettingLayers& layers = gameSettings.layers();
    const settings::Layer one{settings::Layer::Kind::Game, "one"};
    layers.set(one, "framegen.preset", "adaptive-2");
    layers.set(one, settings::scalingResolutionKey, "50");
    layers.set(one, settings::scalingFilterKey.key, "fsr");

    std::vector<std::string> writes;
    std::optional<fs::path> dll{"/steam/Lossless.dll"};
    app::GamePresentation presentation{gameSettings, std::make_unique<RecordingOutput>(writes),
                                       [&dll] {
                                           return dll;
                                       }};
    expect(presentation.active(), "an output makes it active");

    presentation.follow(nullptr, nullptr);
    expect(writes == std::vector<std::string>{"stop"},
           "frame generation is switched off once; scaling waits for the screen");
    writes.clear();

    presentation.setScreen({.width = 1920, .height = 1080, .refreshHz = 60});
    expect(writes == std::vector<std::string>{"output 1920x1080@60", "resize 1920x1080"},
           "the stage gets the screen openSU is on, then games see it");
    writes.clear();
    const library::Game game = gameNamed("one");
    presentation.follow(nullptr, &game);
    expect(writes == std::vector<std::string>{"resize 960x540", "upscale fsr 2"},
           "a launching game gets its size and filter before it is in front");
    writes.clear();

    presentation.follow(&game, &game);
    expect(writes == std::vector<std::string>{"generate /steam/Lossless.dll"},
           "frame generation starts when the game comes in front");
    writes.clear();

    presentation.follow(&game, &game);
    presentation.changed();
    expect(writes.empty(), "nothing is written again while nothing changed");

    layers.set(one, settings::scalingResolutionKey, "75");
    layers.set(one, settings::scalingFilterKey.key, "nis");
    layers.set(one, "framegen.preset", "off");
    presentation.changed();
    expect(writes == std::vector<std::string>{"stop", "upscale nis 2"},
           "frame generation and the filter change at once, the resolution at the next launch");
    writes.clear();

    presentation.follow(nullptr, nullptr);
    expect(writes == std::vector<std::string>{"resize 1920x1080", "upscale linear 2"},
           "the screen and Gamescope's defaults come back when the game is over");
}

void theGameSeesThePlayersScreen(const fs::path& root) {
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "played-screen.json"},
                                   root / "played-screen-settings.json", [](const std::string&) {
                                   }};
    std::vector<std::string> writes;
    app::GamePresentation presentation{gameSettings, std::make_unique<RecordingOutput>(writes), [] {
                                           return std::optional<fs::path>{};
                                       }};
    presentation.setScreen({.width = 1920, .height = 1080, .refreshHz = 60});
    presentation.showOn(settings::ScreenSize{1280, 800});
    const library::Game game = gameNamed("guest");
    presentation.follow(nullptr, &game);
    expect(std::ranges::find(writes, "resize 1280x800") != writes.end(),
           "a game started for a guest renders at the guest's screen");
    writes.clear();

    presentation.showOn(settings::ScreenSize{2560, 1600});
    expect(writes == std::vector<std::string>{"output 2560x1600@60", "resize 2560x1600"},
           "the stage grows to hold a guest screen larger than this one");
    writes.clear();

    presentation.showOn(settings::ScreenSize{1080, 2400});
    expect(writes == std::vector<std::string>{"output 2560x2400@60", "resize 1080x2400"},
           "and on for the guest turned upright");
    writes.clear();

    presentation.showOn(std::nullopt);
    expect(writes == std::vector<std::string>{"output 1920x1080@60", "resize 1920x1080"},
           "the running game and the stage follow the player back to this screen");
    writes.clear();

    presentation.showOn(std::nullopt);
    expect(writes.empty(), "the same screen writes nothing");
}

void aGamesTextReadsAtTheScreensScale(const fs::path& root) {
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "scale.json"},
                                   root / "scale-settings.json", [](const std::string&) {
                                   }};
    settings::SettingLayers& layers = gameSettings.layers();
    layers.set({settings::Layer::Kind::Game, "half"}, settings::scalingResolutionKey, "50");
    std::vector<std::string> writes;
    app::GamePresentation presentation{gameSettings, std::make_unique<RecordingOutput>(writes), [] {
                                           return std::optional<fs::path>{};
                                       }};
    using Environment = std::vector<std::string>;
    presentation.setScreen({.width = 3840, .height = 2160, .refreshHz = 60});
    const library::Game full = gameNamed("full");
    presentation.follow(nullptr, &full);
    expect(presentation.launchEnvironment(2.5F) == Environment{"SDL_VIDEO_X11_SCALING_FACTOR=2.50"},
           "a window made the screen's size draws at the screen's scale");
    expect(presentation.launchEnvironment(1.0F).empty(), "a screen at 1 scales nothing");
    presentation.follow(nullptr, nullptr);
    const library::Game half = gameNamed("half");
    presentation.follow(nullptr, &half);
    expect(presentation.launchEnvironment(2.5F) == Environment{"SDL_VIDEO_X11_SCALING_FACTOR=1.25"},
           "at half the resolution, half the scale");
    presentation.follow(nullptr, nullptr);
    presentation.showOn(settings::ScreenSize{1280, 720});
    presentation.follow(nullptr, &full);
    expect(presentation.launchEnvironment(2.5F).empty(), "a guest's small screen has its own");
}

void aChangedScreenWaitsForTheNextGame(const fs::path& root) {
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "changed-screen.json"},
                                   root / "changed-screen-settings.json", [](const std::string&) {
                                   }};
    gameSettings.layers().set(settings::Layer{settings::Layer::Kind::Game, "half"},
                              settings::scalingResolutionKey, "50");
    std::vector<std::string> writes;
    app::GamePresentation presentation{gameSettings, std::make_unique<RecordingOutput>(writes), [] {
                                           return std::optional<fs::path>{};
                                       }};
    const display::Output handheld{.width = 1920, .height = 1080, .refreshHz = 120};
    const display::Output tv{.width = 3840, .height = 2160, .refreshHz = 60};
    const library::Game half = gameNamed("half");
    presentation.setScreen(handheld);
    presentation.follow(nullptr, &half);
    writes.clear();

    presentation.setScreen(tv);
    presentation.setScreen(tv);
    expect(writes == std::vector<std::string>{"output 3840x2160@60"},
           "a TV is the stage's size at once; the running game keeps the screen it started on");
    writes.clear();

    presentation.follow(nullptr, nullptr);
    expect(writes == std::vector<std::string>{"resize 3840x2160"},
           "with the game over, games see the TV");
    writes.clear();
    presentation.follow(nullptr, &half);
    expect(writes == std::vector<std::string>{"resize 1920x1080"},
           "a share of the screen is a share of the TV for the next launch");
    presentation.follow(nullptr, nullptr);
    writes.clear();

    presentation.setScreen({.width = 3840, .height = 2160, .refreshHz = 120});
    expect(writes == std::vector<std::string>{"output 3840x2160@120", "resize 3840x2160"},
           "another rate alone reaches the games' screen too");
}

void aGuestsGameKeepsTheStage(const fs::path& root) {
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "guest-stage.json"},
                                   root / "guest-stage-settings.json", [](const std::string&) {
                                   }};
    std::vector<std::string> writes;
    app::GamePresentation presentation{gameSettings, std::make_unique<RecordingOutput>(writes), [] {
                                           return std::optional<fs::path>{};
                                       }};
    presentation.setScreen({.width = 3840, .height = 2160, .refreshHz = 60});
    presentation.showOn(settings::ScreenSize{2560, 1600});
    const library::Game game = gameNamed("guest");
    presentation.follow(nullptr, &game);
    writes.clear();

    presentation.setScreen({.width = 1280, .height = 720, .refreshHz = 60});
    expect(writes.empty(), "the host's screen changing leaves a guest's game and picture alone");
    presentation.showOn(settings::ScreenSize{2880, 1800});
    expect(writes == std::vector<std::string>{"resize 2880x1800"},
           "and another guest's screen fits in the stage as it is, not in the host's screen");
    writes.clear();

    presentation.showOn(std::nullopt);
    expect(writes == std::vector<std::string>{"output 1280x720@60", "resize 1280x720"},
           "the player back at the host brings its screen");
    writes.clear();

    presentation.showOn(settings::ScreenSize{1280, 800});
    writes.clear();
    presentation.setScreen({.width = 1920, .height = 1080, .refreshHz = 60});
    presentation.follow(nullptr, nullptr);
    expect(writes == std::vector<std::string>{"output 1920x1080@60", "resize 1920x1080"},
           "and so does the end of the guest's game");
}

void fourKDrawsMoreThanTheScreen(const fs::path& root) {
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "four-k.json"},
                                   root / "four-k-settings.json", [](const std::string&) {
                                   }};
    gameSettings.layers().set(settings::Layer{settings::Layer::Kind::Game, "big"},
                              settings::scalingResolutionKey, std::string{settings::scaling4k});
    std::vector<std::string> writes;
    app::GamePresentation presentation{gameSettings, std::make_unique<RecordingOutput>(writes), [] {
                                           return std::optional<fs::path>{};
                                       }};
    presentation.setScreen({.width = 1280, .height = 800, .refreshHz = 60});
    const library::Game game = gameNamed("big");
    presentation.follow(nullptr, &game);
    expect(std::ranges::find(writes, "resize 3456x2160") != writes.end(),
           "4K is 2160 tall in the screen's shape, shrunk to the screen");

    settings::Schema wide;
    settings::declareScaling(wide, settings::ScreenSize{1280, 800}, settings::Upscaler::Gamescope);
    settings::Schema tall;
    settings::declareScaling(tall, settings::ScreenSize{3840, 2160}, settings::Upscaler::Gamescope);
    const auto offers4k = [](const settings::Schema& schema) {
        const settings::Setting* row = schema.find(settings::scalingResolutionKey);
        return row != nullptr && std::ranges::any_of(row->choices, [](const auto& choice) {
                   return choice.key == settings::scaling4k && choice.label == "4K: 3456 x 2160";
               });
    };
    expect(offers4k(wide), "a smaller screen offers 4K, named by its size");
    const settings::Setting* tallRow = tall.find(settings::scalingResolutionKey);
    expect(tallRow != nullptr && std::ranges::none_of(tallRow->choices,
                                                      [](const auto& choice) {
                                                          return choice.key == settings::scaling4k;
                                                      }),
           "a 4K screen leaves it out");
}

void windowsKeepTheirSizeWhereAsked(const fs::path& root) {
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "windows.json"},
                                   root / "windows-settings.json", [](const std::string&) {
                                   }};
    gameSettings.layers().set(settings::Layer{settings::Layer::Kind::Game, "small"},
                              settings::scalingWindowKey.key, "own");
    std::vector<std::string> writes;
    app::GamePresentation presentation{gameSettings, std::make_unique<RecordingOutput>(writes), [] {
                                           return std::optional<fs::path>{};
                                       }};
    presentation.setScreen({.width = 1920, .height = 1080, .refreshHz = 60});
    const library::Game filled = gameNamed("filled");
    presentation.follow(nullptr, &filled);
    expect(std::ranges::none_of(writes,
                                [](const std::string& write) {
                                    return write.starts_with("windows");
                                }),
           "a resizable window fills the screen, as Gamescope starts");
    const library::Game small = gameNamed("small");
    presentation.follow(nullptr, &small);
    expect(std::ranges::find(writes, "windows keep their size") != writes.end(),
           "a game set to its own window size keeps it");
    presentation.follow(nullptr, nullptr);
    expect(writes.back() == "windows fill", "and the next game's windows fill again");
}

void summariesNoteTheSession(const fs::path& root) {
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "outside.json"},
                                   root / "settings.json", [](const std::string&) {
                                   }};
    const app::GamePresentation presentation{gameSettings, nullptr, [] {
                                                 return std::optional<fs::path>{};
                                             }};
    expect(!presentation.active(), "no output, not active");
    const settings::SettingLookup none = [](std::string_view) {
        return std::string{};
    };
    const app::PresentationSummary frameGen = presentation.frameGenSummary(none, "Global");
    expect(frameGen.id == "framegen.summary" &&
               frameGen.note ==
                   "Needs Lossless Scaling, installed through Steam · outside " OPENSU_DISPLAY_NAME
                   "'s Gamescope session, for games the libretro runner plays",
           "frame generation's note names what it needs and where it applies");
    const app::PresentationSummary scaling = presentation.scalingSummary(none, "Global");
    expect(scaling.id == "scaling.summary" &&
               scaling.note.ends_with(" · applies in " OPENSU_DISPLAY_NAME "'s Gamescope session"),
           "scaling's note says where it applies");
}

void streamRateResolves(const fs::path& root) {
    app::GameSettings gameSettings{settings::GameSettingsStore{root / "stream-rate.json"},
                                   root / "stream-rate-settings.json", [](const std::string&) {
                                   }};
    settings::SettingLayers& layers = gameSettings.layers();
    const settings::LayerKeys keys{"lan:host:game", {}, {}, false};
    expect(settings::resolveRemoteStreamRate(layers, keys) == 0,
           "a remote game streams at its own rate by default");
    layers.set(settings::Layer{settings::Layer::Kind::Global, {}},
               settings::remoteStreamRateKey.key, "30");
    expect(settings::resolveRemoteStreamRate(layers, keys) == 30, "the global 30 fps applies");
    layers.set(settings::Layer{settings::Layer::Kind::Game, "lan:host:game"},
               settings::remoteStreamRateKey.key, "game");
    expect(settings::resolveRemoteStreamRate(layers, keys) == 0, "the game's own layer wins");
    expect(settings::resolveRemoteFillsSlowed(layers, keys),
           "a guest generates frames when it slows the stream by default");
    layers.set(settings::Layer{settings::Layer::Kind::Game, "lan:host:game"},
               settings::remoteSlowedKey.key, "as-is");
    expect(!settings::resolveRemoteFillsSlowed(layers, keys), "the player can show it as it comes");
    expect(settings::resolveRemotePriority(layers, keys) == "balanced",
           "a remote game's stream is balanced by default");
    layers.set(settings::Layer{settings::Layer::Kind::Game, "lan:host:game"},
               settings::remoteSlowedKey.key, "generate");
    layers.set(settings::Layer{settings::Layer::Kind::Global, {}}, settings::remotePriorityKey.key,
               "fluidity");
    expect(settings::resolveRemotePriority(layers, keys) == "fluidity" &&
               !settings::resolveRemoteFillsSlowed(layers, keys),
           "Prefer fluidity drops no frames, so none are generated");
}

} // namespace

int main() try {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "game_presentation"};
    followsAndWritesChangesOnly(scratch.path());
    theGameSeesThePlayersScreen(scratch.path());
    aGamesTextReadsAtTheScreensScale(scratch.path());
    aChangedScreenWaitsForTheNextGame(scratch.path());
    aGuestsGameKeepsTheStage(scratch.path());
    fourKDrawsMoreThanTheScreen(scratch.path());
    windowsKeepTheirSizeWhereAsked(scratch.path());
    summariesNoteTheSession(scratch.path());
    streamRateResolves(scratch.path());
    std::puts("game_presentation: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
