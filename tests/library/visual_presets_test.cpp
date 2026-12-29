// The visual preset catalog: the shipped file parses, Auto Console finds a console's own preset,
// a preset applies its shader (or its filter without the pack), aspect and the art that is
// downloaded, and a malformed catalog is refused.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include "library/emulator_catalog.hpp"
#include "library/rom_systems.hpp"
#include "library/visual_presets.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::library::roms;
using opensu::settings::Aspect;
using opensu::settings::Filter;
using opensu::settings::VideoSettings;
using opensu::test::expect;
using opensu::test::need;

constexpr std::string_view small = R"({
  "art": [{"id": "tv", "url": "https://art.example/tv.png", "size": 4,
           "sha256": "0000000000000000000000000000000000000000000000000000000000000000"}],
  "presets": [
    {"id": "crt", "shader": "crt/crt-lottes.slangp", "filter": "crt", "aspect": "4:3",
     "landscape": {"art": "tv", "picture": [10, 20, 30, 40]}},
    {"id": "nes", "consoles": ["nes"], "portrait": {"art": "tv", "picture": [1, 2, 3, 4]}}
  ]})";

void shippedParses() {
    const VisualPresets shipped = VisualPresets::shipped(OPENSU_ASSETS_DIR, "/data");
    expect(shipped.find("crt") != nullptr, "CRT is in the shipped catalog");
    expect(shipped.forConsole("nes") != nullptr && shipped.forConsole("psx") != nullptr,
           "the NES and the PlayStation have presets of their own");
    expect(shipped.chosen("auto-console", "nes") == shipped.forConsole("nes") &&
               shipped.chosen("none", "nes") == nullptr,
           "Auto Console picks the console's own, None picks none");
    const EmulatorCatalog catalog = EmulatorCatalog::shipped(OPENSU_ASSETS_DIR, {});
    for (const RomSystem& system : romSystems()) {
        const bool played =
            std::ranges::any_of(catalog.entries(), [&system](const EmulatorEntry& entry) {
                return entry.builtIn() && entry.serves(system.key);
            });
        if (!played) {
            continue;
        }
        const VisualPreset* look = shipped.chosen("auto-console", system.key);
        expect(look != nullptr, "Auto Console changes the picture on every console a core plays");
        VideoSettings video;
        if (look != nullptr) {
            shipped.apply(*look, video, "/no-pack");
            expect(look->landscape || video.filter != Filter::None,
                   "and without the shader pack a filter does");
        }
    }
    for (const PresetArt& art : shipped.art()) {
        constexpr std::string_view raw = "https://raw.githubusercontent.com/";
        const std::string_view url = art.url;
        const std::string_view path = url.substr(std::min(raw.size(), url.size()));
        const std::size_t repository = path.find('/', path.find('/') + 1);
        expect(url.starts_with(raw) && (path.starts_with("libretro/common-overlays/") ||
                                        path.starts_with("SomeoneIsWorking/port-assets/")),
               "every image comes from libretro common-overlays or port-assets");
        expect(path.substr(repository + 1).find_first_not_of("0123456789abcdef") == 40,
               "at a commit, never a branch");
        expect(shipped.fileOf(art) == fs::path{"/data/overlays"} / (art.id + ".png"),
               "and is kept under the data folder's overlays");
    }
}

void appliesWhatIsHere() {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "visual-presets";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "overlays");
    fs::create_directories(root / "shaders" / "crt");
    std::string error;
    const VisualPresets presets =
        need(VisualPresets::parse(small, root / "overlays", error), "a small catalog parses");
    const VisualPreset& crt = *presets.find("crt");

    VideoSettings video;
    expect(presets.gapsOf(crt, root / "shaders") == PresetGaps{.shader = true, .frame = true},
           "the shader and the art not downloaded are both missing");
    presets.apply(crt, video, root / "shaders");
    expect(video.shaderPreset.empty() && video.filter == Filter::Crt &&
               video.aspect == Aspect::FourThree && !video.landscapeArt,
           "without the pack its filter stands in, and no frame without the art");

    std::ofstream{root / "shaders" / "crt" / "crt-lottes.slangp"} << "x";
    std::ofstream{root / "overlays" / "tv.png", std::ios::binary} << "abcd";
    video = {};
    expect(!presets.gapsOf(crt, root / "shaders").any(), "with both nothing is missing");
    presets.apply(crt, video, root / "shaders");
    expect(video.shaderPreset == root / "shaders" / "crt" / "crt-lottes.slangp",
           "its shader from the pack");
    expect(video.landscapeArt && video.landscapeArt->image == root / "overlays" / "tv.png" &&
               video.landscapeArt->x == 10 && video.landscapeArt->height == 40 &&
               !video.portraitArt,
           "its landscape frame with the picture rect");
    expect(presets.missing().empty() && presets.downloadedCount() == 1, "the art counts as here");
    expect(presets.remove(error) && !presets.missing().empty(), "and is removed");
}

void malformedIsRefused() {
    std::string error;
    expect(!VisualPresets::parse(R"({"art": [], "presets": [{"id": "crt",
               "landscape": {"art": "tv", "picture": [0, 0, 1, 1]}}]})",
                                 "/o", error) &&
               error.find("not listed") != std::string::npos,
           "art that is not listed is refused");
    expect(!VisualPresets::parse(R"({"art": [{"id": "tv", "url": "http://a/b.png", "size": 1,
               "sha256": "0000000000000000000000000000000000000000000000000000000000000000"}],
               "presets": []})",
                                 "/o", error) &&
               error.find("HTTPS") != std::string::npos,
           "art over plain HTTP is refused");
    expect(!VisualPresets::parse(R"({"art": [], "presets": [{"id": "x", "aspect": "wide"}]})", "/o",
                                 error),
           "an aspect that is no choice is refused");
}

} // namespace

int main() try {
    shippedParses();
    appliesWhatIsHere();
    malformedIsRefused();
    std::puts("visual_presets: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
