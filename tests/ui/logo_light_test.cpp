// A logo too dark for a dark scene is brightened in its own colours, and any other is left alone.
#include "logo_light.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "gpu2d/image/bitmap.hpp"

#include "check.hpp"
#include "support/test_main.hpp"
#include "theme/contrast.hpp"

namespace {

using gpu2d::image::Bitmap;
using opensu::test::expect;
using opensu::theme::Colour;
using opensu::ui::litForDark;
using opensu::ui::shadedForLight;

constexpr Colour dark{40, 40, 40, 255};

/// Ten pixels, the first `other` of them in a second colour, then a clear one.
Bitmap logoOf(Colour colour, Colour second = {}, int other = 0) {
    Bitmap out{.width = 11, .height = 1, .rgba = {}};
    for (int x = 0; x < 11; ++x) {
        const Colour pixel = x == 10 ? Colour{0, 0, 0, 0} : x < other ? second : colour;
        out.rgba.insert(out.rgba.end(), {pixel.r, pixel.g, pixel.b, pixel.a});
    }
    return out;
}

Colour pixelOf(const Bitmap& logo, int x) {
    const std::size_t at = logo.offset(x, 0);
    return Colour{logo.rgba[at], logo.rgba[at + 1], logo.rgba[at + 2], logo.rgba[at + 3]};
}

void readableLogosStay() {
    const Bitmap white = logoOf(Colour{250, 250, 250, 255});
    expect(litForDark(white).rgba == white.rgba, "a white logo stays");
    const Bitmap red = logoOf(Colour{200, 0, 0, 255});
    expect(litForDark(red).rgba == red.rgba, "a bright red one stays");
    const Bitmap plate = logoOf(Colour{0, 0, 0, 255}, Colour{250, 250, 250, 255}, 2);
    expect(litForDark(plate).rgba == plate.rgba, "white words on a black plate stay");
    const Bitmap clear = logoOf(Colour{0, 0, 0, 0});
    expect(litForDark(clear).rgba == clear.rgba, "a clear one stays");
}

void darkLogosAreLit() {
    const Bitmap black = litForDark(logoOf(Colour{0, 0, 0, 255}));
    expect(pixelOf(black, 0).r > 220 && pixelOf(black, 0).b > 220, "a black logo is near white");
    expect(pixelOf(black, 10).a == 0, "what is clear stays clear");
    const Colour blue = pixelOf(litForDark(logoOf(Colour{20, 70, 110, 255})), 0);
    expect(opensu::theme::contrast(blue, dark) >= 3.0f, "a dark blue logo can be read");
    expect(blue.b > 200 && blue.b > blue.g && blue.g > blue.r + 60, "and is still blue");
    const Colour violet = pixelOf(litForDark(logoOf(Colour{25, 0, 50, 255})), 0);
    expect(opensu::theme::contrast(violet, dark) >= 2.9f && violet.b > violet.r &&
               violet.r > violet.g,
           "a violet one takes some white and is still violet");
}

void paleLogosAreShaded() {
    constexpr Colour light{235, 228, 240, 255};
    const Bitmap dark = logoOf(Colour{40, 20, 60, 255});
    expect(shadedForLight(dark).rgba == dark.rgba, "a dark logo stays on a light ground");
    const Bitmap mixed =
        shadedForLight(logoOf(Colour{250, 250, 250, 255}, Colour{200, 0, 0, 255}, 3));
    expect(opensu::theme::contrast(pixelOf(mixed, 9), light) >= 4.5f, "its white words are dark");
    expect(pixelOf(mixed, 0) == Colour{200, 0, 0, 255}, "and its red ones red");
    expect(pixelOf(mixed, 10).a == 0, "what is clear stays clear");
}

} // namespace

int main() try {
    readableLogosStay();
    darkLogosAreLit();
    paleLogosAreShaded();
    std::printf("logo_light: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
