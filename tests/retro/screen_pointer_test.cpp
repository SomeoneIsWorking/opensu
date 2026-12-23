// What a core reads of the fingers and the mouse on its picture.
#include "screen_pointer.hpp"

#include <cstdio>

#include <libretro.h>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::retro::ScreenPointer;
using opensu::test::expect;
using opensu::touch::Finger;
using Phase = Finger::Phase;

constexpr opensu::touch::Box picture{100.0F, 0.0F, 200.0F, 400.0F};

bool down(const ScreenPointer& pointer, unsigned index = 0) {
    return pointer.state(index, RETRO_DEVICE_ID_POINTER_PRESSED) != 0;
}

void places() {
    ScreenPointer pointer;
    pointer.shownAt(picture);
    pointer.take({1, 200.0F, 200.0F, Phase::Down});
    expect(down(pointer) && pointer.state(0, RETRO_DEVICE_ID_POINTER_X) == 0 &&
               pointer.state(0, RETRO_DEVICE_ID_POINTER_Y) == 0,
           "the picture's middle is 0, 0");
    pointer.take({1, 500.0F, -20.0F, Phase::Move});
    expect(pointer.state(0, RETRO_DEVICE_ID_POINTER_X) == 0x7fff &&
               pointer.state(0, RETRO_DEVICE_ID_POINTER_Y) == -0x7fff,
           "a finger dragged off it stays at its edge");
    pointer.take({2, 150.0F, 300.0F, Phase::Down});
    expect(pointer.state(0, RETRO_DEVICE_ID_POINTER_COUNT) == 2 && down(pointer, 1),
           "a second finger is the next index");
    pointer.release();
    expect(!down(pointer), "released, nothing is down");
}

void offThePicture() {
    ScreenPointer pointer;
    pointer.shownAt(picture);
    pointer.take({1, 20.0F, 20.0F, Phase::Down});
    pointer.take({1, 200.0F, 200.0F, Phase::Move});
    expect(!down(pointer), "a finger that went down beside the picture points at nothing");
}

void shortTap() {
    ScreenPointer pointer;
    pointer.shownAt(picture);
    pointer.take({1, 200.0F, 200.0F, Phase::Down});
    pointer.take({1, 200.0F, 200.0F, Phase::Up});
    expect(down(pointer), "a tap within a frame waits for the core to read it");
    pointer.ran();
    expect(!down(pointer), "and is let go once it did");
    pointer.take({1, 200.0F, 200.0F, Phase::Down});
    pointer.ran();
    pointer.take({1, 200.0F, 200.0F, Phase::Up});
    expect(!down(pointer), "one read already lifts at once");
}

} // namespace

int main() try {
    places();
    offThePicture();
    shortTap();
    std::printf("screen_pointer: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
