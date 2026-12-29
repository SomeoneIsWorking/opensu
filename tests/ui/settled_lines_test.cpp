// A tile's words keep their lines while the tile grows, though the font measures in steps.
#include "settled_lines.hpp"

#include <cmath>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::test::expect;

/// Every letter half an em wide at the nearest quarter pixel, as the interface's font rounds.
class SteppedText final : public gpu2d::ui::Typesetter {
  public:
    float measure(std::string_view text, float size) override {
        return static_cast<float>(text.size()) * 0.5f * std::round(size * 4.0f) / 4.0f;
    }
    float lineHeight(float size) override {
        return size;
    }
    void draw(gpu2d::Canvas& /*canvas*/, std::string_view /*text*/, gpu2d::Point /*topLeft*/,
              float /*size*/, gpu2d::Colour /*colour*/) override {
    }
    void drawOutline(gpu2d::Canvas& /*canvas*/, std::string_view /*text*/, gpu2d::Point /*topLeft*/,
                     float /*size*/, float /*outline*/, gpu2d::Colour /*colour*/) override {
    }
    void print(gpu2d::Fingerprint& /*out*/) const override {
    }
};

void linesStayWhileTheTileGrows() {
    SteppedText text;
    for (int step = 0; step <= 400; ++step) {
        const float size = 14.0f + static_cast<float>(step) * 0.01f;
        expect(opensu::ui::settledLines(text, "Playing Astro Bot", size * 8.52f, size).size() == 1,
               "a caption that just fits its tile stays on one line at every size");
        expect(opensu::ui::settledLines(text, "Playing Astro Bot", size * 8.4f, size).size() == 2,
               "and one that does not stays on two");
    }
}

} // namespace

int main() try {
    linesStayWhileTheTileGrows();
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
