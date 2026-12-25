// The palette in the focused game's colours: it waits for the focus to rest, fades there and comes
// to a stop, passes by the games in between, and goes back to the theme's own.
#include "game_tint.hpp"

#include <chrono>
#include <cstdio>
#include <optional>

#include "check.hpp"
#include "support/test_main.hpp"
#include "theme/contrast.hpp"

namespace {

using namespace std::chrono_literals;
using opensu::test::expect;
using opensu::theme::GameColours;
using opensu::theme::GameColourUse;
using opensu::theme::Palette;
using opensu::ui::GameTint;

constexpr GameColours red{{0xC0, 0x20, 0x20, 255}, {0xE0, 0x90, 0x20, 255}};
constexpr GameColours green{{0x20, 0xA0, 0x40, 255}, {0x20, 0x80, 0xC0, 255}};

void fadesOnceTheFocusRests() {
    const Palette own;
    const Palette inRed = opensu::theme::inGameColours(own, red);
    GameTint tint;
    tint.setTheme(own, GameColourUse::Accents);
    const GameTint::Clock::time_point start{};
    tint.follow(red, start);
    expect(!tint.step(start) && tint.palette() == own, "a game just focused changes nothing");
    tint.follow(red, start + GameTint::rest);
    expect(tint.step(start + GameTint::rest), "once the focus rested the palette moves");
    const auto middle = start + GameTint::rest + GameTint::fade / 2;
    expect(tint.step(middle) && tint.palette() != own && tint.palette() != inRed,
           "half way it is between the two");
    const auto there = start + GameTint::rest + GameTint::fade;
    expect(tint.step(there) && tint.palette() == inRed, "it ends in the game's colours");
    expect(!tint.step(there + 1s), "and is still from there on");
}

void sepiaArtGivesNoOlive() {
    constexpr opensu::theme::Colour sand{0xC8, 0xAE, 0x4C, 255};
    const Palette warm = opensu::theme::inGameColours(Palette{}, GameColours{sand, sand});
    for (const opensu::theme::Colour each :
         {warm.accent, warm.accentEnd, warm.focusFill, warm.focusFillEnd}) {
        expect(each.r > each.g && static_cast<float>(each.r - each.b) * 0.72f >=
                                      static_cast<float>(each.g - each.b),
               "sand coloured art gives amber and orange, not olive");
    }
}

void passesTheGamesInBetween() {
    const Palette own;
    GameTint tint;
    tint.setTheme(own, GameColourUse::Accents);
    GameTint::Clock::time_point now{};
    for (int i = 0; i < 20; ++i) {
        tint.follow(i % 2 == 0 ? red : green, now);
        expect(!tint.step(now), "a focus on the move never tints");
        now += GameTint::rest / 2;
    }
}

void goesBackToTheTheme() {
    const Palette own;
    GameTint tint;
    tint.setTheme(own, GameColourUse::Accents);
    const GameTint::Clock::time_point now{};
    tint.follow(red, now);
    tint.settle();
    expect(tint.palette() == opensu::theme::inGameColours(own, red), "a still frame is there");
    tint.follow(std::nullopt, now);
    static_cast<void>(tint.step(now + GameTint::rest));
    expect(tint.step(now + GameTint::rest + GameTint::fade) && tint.palette() == own,
           "what is no game takes the theme's own colours");
    tint.follow(red, now);
    tint.settle();
    tint.setTheme(own, GameColourUse::None);
    expect(tint.palette() == own, "a theme that keeps its colours has them at once");
    tint.follow(green, now + 1s);
    expect(!tint.step(now + 5s) && tint.palette() == own, "and no game changes them");
}

/// Every colour in the game's hue, as bright as it was, and back.
void aThemeMayGoAllTheWay() {
    using opensu::theme::Colour;
    Palette own;
    own.ground = Colour{0x29, 0x11, 0x61, 255};
    own.surface = Colour{0x39, 0x23, 0x6D, 200};
    GameTint tint;
    tint.setTheme(own, GameColourUse::Full);
    tint.follow(green, GameTint::Clock::time_point{});
    tint.settle();
    const Palette& shown = tint.palette();
    expect(shown.ground.g > shown.ground.r && shown.ground.g > shown.ground.b &&
               shown.ink.g > shown.ink.r,
           "the ground and the ink are green");
    for (const opensu::theme::PaletteColour& each : opensu::theme::paletteColours) {
        const float was = opensu::theme::luminance(own.*each.colour);
        const float now = opensu::theme::luminance(shown.*each.colour);
        expect(now > was - 0.01f && now < was + 0.01f, "every colour is as bright as it was");
    }
    expect(shown.surface.a == 200 && shown.danger == own.danger && shown.onAccent == own.onAccent,
           "what is see-through stays so, what warns stays red and white stays white");
    tint.follow(std::nullopt, GameTint::Clock::time_point{});
    tint.settle();
    expect(tint.palette() == own, "and without a game all of it is the theme's");
}

} // namespace

int main() try {
    sepiaArtGivesNoOlive();
    fadesOnceTheFocusRests();
    passesTheGamesInBetween();
    goesBackToTheTheme();
    aThemeMayGoAllTheWay();
    std::printf("game_tint: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
