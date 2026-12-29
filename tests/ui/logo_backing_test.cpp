// A logo keeps its own colours; one that would not read gets a glow or a shade behind it.
#include "logo_backing.hpp"

#include <cstddef>
#include <cstdio>

#include "gpu2d/image/bitmap.hpp"

#include "check.hpp"
#include "support/test_main.hpp"
#include "theme/contrast.hpp"

namespace {

using gpu2d::image::Bitmap;
using opensu::test::expect;
using opensu::theme::Colour;
using opensu::ui::logoOnBacking;

constexpr int side = 12;
constexpr int margin = 6;

/// A square, its left `other` columns in a second colour.
Bitmap logoOf(Colour colour, Colour second = {}, int other = 0) {
    Bitmap out{.width = side, .height = side, .rgba = {}};
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            const Colour pixel = x < other ? second : colour;
            out.rgba.insert(out.rgba.end(), {pixel.r, pixel.g, pixel.b, pixel.a});
        }
    }
    return out;
}

Colour pixelOf(const Bitmap& logo, int x, int y) {
    const std::size_t at = logo.offset(x, y);
    return Colour{logo.rgba[at], logo.rgba[at + 1], logo.rgba[at + 2], logo.rgba[at + 3]};
}

/// Whether `backed` holds `logo` with every solid pixel as it was.
bool keeps(const Bitmap& backed, const Bitmap& logo) {
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            const Colour own = pixelOf(logo, x, y);
            if (own.a == 255 && pixelOf(backed, x + margin, y + margin) != own) {
                return false;
            }
        }
    }
    return backed.width == side + margin * 2 && backed.height == side + margin * 2;
}

/// The pixel just outside the logo's left edge.
Colour beside(const Bitmap& backed) {
    return pixelOf(backed, margin - 1, margin + side / 2);
}

constexpr Colour white{250, 250, 250, 255};
constexpr Colour navy{20, 40, 80, 255};

void readableLogosStandAlone() {
    for (const Colour colour : {white, Colour{200, 0, 0, 255}}) {
        const Bitmap backed = logoOnBacking(logoOf(colour), false, margin);
        expect(keeps(backed, logoOf(colour)), "a bright logo keeps its colours");
        expect(beside(backed).a == 0, "with nothing behind it on a dark ground");
    }
    const Bitmap plate = logoOnBacking(logoOf(Colour{0, 0, 0, 255}, white, 3), false, margin);
    expect(beside(plate).a == 0, "nor behind white words on a black plate");
    expect(beside(logoOnBacking(logoOf(navy), true, margin)).a == 0,
           "nor behind a dark logo on a light ground");
    expect(beside(logoOnBacking(logoOf(opensu::theme::none), false, margin)).a == 0,
           "nor behind a clear one");
}

void darkLogosGlow() {
    const Bitmap backed = logoOnBacking(logoOf(navy), false, margin);
    expect(keeps(backed, logoOf(navy)), "a navy logo keeps its colours");
    expect(beside(backed).a > 150 && beside(backed).r > 220, "with a pale glow round it");
    expect(pixelOf(backed, 0, 0).a < 20, "which is gone at the margin's corner");
}

void paleLogosAreShaded() {
    const Bitmap mixed = logoOf(white, Colour{200, 0, 0, 255}, 3);
    const Bitmap backed = logoOnBacking(mixed, true, margin);
    expect(keeps(backed, mixed), "a white and red logo keeps its colours");
    expect(beside(backed).a > 150 && beside(backed).r < 60, "with a dark shade round it");
}

} // namespace

int main() try {
    readableLogosStandAlone();
    darkLogosGlow();
    paleLogosAreShaded();
    std::printf("logo_backing: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
