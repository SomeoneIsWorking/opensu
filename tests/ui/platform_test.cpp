// The platform table, built from the compiled frame gradients.
#include "platform.hpp"
#include "platform_stroke.hpp"

#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using paintedwall::test::expect;
using paintedwall::ui::Platforms;

} // namespace

int main() try {
    const Platforms platforms;
    expect(platforms.size() == paintedwall::ui::kStrokeGradients.size(),
           "one platform per gradient");
    const auto* psx = platforms.find("PSX");
    expect(psx != nullptr, "a key matches whatever its case");
    expect(psx->strokeFrom == 0xb8b0de && psx->strokeTo == 0xc7acff, "with its gradient");
    const auto* steam = platforms.forSource(paintedwall::library::Source::Steam);
    expect(steam != nullptr && steam->key == "steam", "a Steam title is framed as Steam");
    expect(platforms.forSource(paintedwall::library::Source::Rom) == nullptr,
           "a ROM is framed by its system, not its source");
    expect(platforms.find("no-such-console") == nullptr, "an unknown key has no frame");

    paintedwall::library::Game rom;
    rom.source = paintedwall::library::Source::Rom;
    rom.sourceId = "psx";
    expect(platforms.forItem(rom) == psx, "a ROM tile is framed by its system");
    paintedwall::library::Game store;
    store.source = paintedwall::library::Source::Steam;
    expect(platforms.forItem(store) == steam, "a store tile is framed by its store");
    paintedwall::library::Console console;
    console.system = "psx";
    expect(platforms.forItem(console) == psx, "a console card is framed by its system");
    expect(platforms.forItem(paintedwall::library::Giveaways{}) == nullptr,
           "Giveaways has no frame");
    std::printf("platform: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
