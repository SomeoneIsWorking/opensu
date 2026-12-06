// Vibration strength: Global's value, a game's own over it, and a damaged value falling back.
#include "settings/rumble_settings.hpp"

#include <cstdio>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace paintedwall::settings;
using paintedwall::test::expect;

void aGameOverridesGlobal() {
    SettingLayers layers;
    const LayerKeys game{.game = "steam:1", .system = {}, .emulator = {}, .libretro = false};
    expect(resolveRumble(layers, game) == 100, "full strength until set");
    layers.set(Layer{}, std::string{rumbleKey}, "60");
    expect(resolveRumble(layers, game) == 60 && resolveRumble(layers, LayerKeys{}) == 60,
           "Global's strength is every game's");
    layers.set(Layer{Layer::Kind::Game, "steam:1"}, std::string{rumbleKey}, "0");
    expect(resolveRumble(layers, game) == 0 && resolveRumble(layers, LayerKeys{}) == 60,
           "a game's own is its alone");
    layers.set(Layer{Layer::Kind::Game, "steam:1"}, std::string{rumbleKey}, "150");
    expect(resolveRumble(layers, game) == 100, "a value out of the range is the default");
    Schema schema;
    declareRumble(schema);
    const Setting* setting = schema.find(rumbleKey);
    expect(setting != nullptr && setting->section == controlsSection && setting->accepts("40") &&
               !setting->accepts("101"),
           "it is a Controls slider from 0 to 100");
}

} // namespace

int main() try {
    aGameOverridesGlobal();
    std::puts("rumble_settings: all checks passed");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
