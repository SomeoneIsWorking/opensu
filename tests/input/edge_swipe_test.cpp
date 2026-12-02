// A finger that goes down at the left edge and moves right far enough is a swipe in, once; one
// that starts further in, moves mostly up or down, or lifts short of it is not.
#include "input/edge_swipe.hpp"

#include <cstdio>
#include <vector>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using paintedwall::input::EdgeSwipe;
using paintedwall::input::edgeSwipeStartDp;
using paintedwall::input::edgeSwipeTravelDp;
using paintedwall::test::expect;
using paintedwall::touch::Finger;

constexpr float dp = 2.0F;

Finger at(std::uint64_t id, float x, float y, Finger::Phase phase) {
    return Finger{.id = id, .x = x, .y = y, .phase = phase};
}

void inFromTheEdge() {
    EdgeSwipe swipe;
    const std::vector<Finger> down{at(1, 4.0F, 300.0F, Finger::Phase::Down)};
    expect(!swipe.feed(down, dp), "going down at the edge is no swipe yet");
    const std::vector<Finger> short_{
        at(1, 4.0F + (edgeSwipeTravelDp * dp / 2), 305.0F, Finger::Phase::Move)};
    expect(!swipe.feed(short_, dp), "half the travel is no swipe");
    const std::vector<Finger> far{
        at(1, 4.0F + (edgeSwipeTravelDp * dp), 310.0F, Finger::Phase::Move)};
    expect(swipe.feed(far, dp), "the whole travel to the right is a swipe in");
    const std::vector<Finger> further{at(1, 200.0F, 310.0F, Finger::Phase::Move)};
    expect(!swipe.feed(further, dp), "one finger swipes once");
}

void notASwipe() {
    EdgeSwipe swipe;
    const float inside = (edgeSwipeStartDp * dp) + 1.0F;
    const std::vector<Finger> inner{at(1, inside, 300.0F, Finger::Phase::Down),
                                    at(1, inside + 200.0F, 300.0F, Finger::Phase::Move)};
    expect(!swipe.feed(inner, dp), "a finger that went down away from the edge");
    const std::vector<Finger> upward{at(2, 2.0F, 300.0F, Finger::Phase::Down),
                                     at(2, 90.0F, 100.0F, Finger::Phase::Move)};
    expect(!swipe.feed(upward, dp), "a finger moving more up than across");
    const std::vector<Finger> lifted{at(3, 2.0F, 300.0F, Finger::Phase::Down),
                                     at(3, 20.0F, 300.0F, Finger::Phase::Up),
                                     at(3, 200.0F, 300.0F, Finger::Phase::Move)};
    expect(!swipe.feed(lifted, dp), "a finger lifted short of the travel");
}

} // namespace

int main() try {
    inFromTheEdge();
    notASwipe();
    std::puts("edge_swipe: ok");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
