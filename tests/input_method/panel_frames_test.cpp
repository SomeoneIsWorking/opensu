// The keyboard panel's frames: none while unchanged, at most one while hidden.
#include "input_method/panel_frames.hpp"

#include <cstdio>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::input_method::PanelFrames;
using opensu::test::expect;

void firstFrame() {
    PanelFrames frames;
    expect(frames.take(), "the first frame is drawn");
    expect(!frames.take(), "it is drawn once");
}

void unchanged() {
    PanelFrames frames;
    expect(frames.take(), "the first frame is drawn");
    frames.shown();
    expect(!frames.take(), "an unchanged panel draws nothing after its frame is shown");
}

void hidden() {
    PanelFrames frames;
    expect(frames.take(), "the first frame is drawn");
    int drawn = 0;
    for (int i = 0; i < 100; ++i) {
        frames.change();
        drawn += frames.take() ? 1 : 0;
    }
    expect(drawn == 0, "a panel whose frame is never shown draws no more frames");
    frames.shown();
    expect(frames.take(), "once shown, the changes since are drawn in one frame");
    expect(!frames.take(), "and only one");
}

void missed() {
    PanelFrames frames;
    expect(frames.take(), "the first frame is drawn");
    frames.missed();
    expect(frames.take(), "a frame that could not be drawn is drawn next time");
}

} // namespace

int main() try {
    firstFrame();
    unchanged();
    hidden();
    missed();
    std::printf("panel_frames: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
