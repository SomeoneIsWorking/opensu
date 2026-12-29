// Controller the game sees: Xbox until the player picks PlayStation for that game.
#include "settings/pad_shown_setting.hpp"

#include <cstdio>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu::settings;
using opensu::test::expect;

void aGameIsGivenPlayStationAlone() {
    SettingLayers layers;
    const LayerKeys game{.game = "steam:1", .system = {}, .emulator = {}, .libretro = false};
    const LayerKeys other{.game = "steam:2", .system = {}, .emulator = {}, .libretro = false};
    expect(!showsPlayStationPad(layers, game), "an Xbox pad until set");
    layers.set(Layer{Layer::Kind::Game, "steam:1"}, padShownKey, "playstation");
    expect(showsPlayStationPad(layers, game) && !showsPlayStationPad(layers, other),
           "PlayStation for the game it is set for");
    Schema schema;
    declarePadShown(schema);
    const Setting* setting = schema.find(padShownKey);
    expect(setting != nullptr && setting->section == controlsSection &&
               setting->accepts("playstation") && !setting->accepts("nintendo"),
           "one of the controllers offered");
}

} // namespace

int main() try {
    aGameIsGivenPlayStationAlone();
    std::puts("pad_shown_setting: all checks passed");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
