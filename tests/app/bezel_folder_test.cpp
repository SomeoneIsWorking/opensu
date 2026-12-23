// The player's own overlays: found with their folders, taken by name or by the game's, and never
// from outside their folder.
#include "bezel_folder.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include "library/shader_pack.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;

void write(const std::filesystem::path& file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream{file} << "png";
}

void overlaysAreListedAndTaken() {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "bezels"};
    const std::filesystem::path root = scratch.path() / "bezels";
    expect(app::bezelsIn(root).empty(), "no folder holds no overlays");
    write(root / "SNES/F-Zero (USA).png");
    write(root / "SNES/F-Zero (USA).cfg");
    write(root / "plain.png");
    write(scratch.path() / "outside.png");
    const std::vector<library::roms::ShaderPreset> found = app::bezelsIn(root);
    expect(found.size() == 2 && found[0].path == "plain.png" && found[1].folder == "SNES" &&
               found[1].name == "F-Zero (USA)",
           "the PNGs are found with their folders");
    const std::optional<settings::FrameArt> named =
        app::bezelFor("plain.png", root, "/roms/F-Zero (USA).sfc");
    expect(named && named->image == root / "plain.png" && named->width == 0,
           "one is taken by its path, its picture in its own hole");
    const std::optional<settings::FrameArt> own =
        app::bezelFor("SNES/", root, "/roms/F-Zero (USA).sfc");
    expect(own && own->image == root / "SNES/F-Zero (USA).png", "a folder gives the game's own");
    expect(!app::bezelFor("SNES/", root, "/roms/Another.sfc"), "or none for a game without one");
    expect(!app::bezelFor("../outside.png", root, "/roms/a.sfc") && !app::bezelFor("", root, "a"),
           "nothing outside the folder is taken, and nothing for None");
}

} // namespace

int main() try {
    overlaysAreListedAndTaken();
    std::printf("bezel folder: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
