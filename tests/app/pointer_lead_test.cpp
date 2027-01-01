// A tap on a game that hides its cursor: the window lets go of the pointer for the finger, and SDL
// then reports the pointer put back. The finger still leads, or the tap clicks where the mouse was.
#include <cstdio>

#include "pointer_lead.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::app::PointerLead;
using opensu::test::expect;

void aFingerKeepsTheLeadAsThePointerIsPutBack() {
    PointerLead lead;
    lead.moved(true, 900.0F, 100.0F);
    lead.pressed(true);
    lead.moved(false, 0.0F, 0.0F);
    expect(lead.finger(), "the pointer put back is not the mouse moving");
}

void aMouseThatMovesOrClicksTakesTheLead() {
    PointerLead lead;
    lead.pressed(true);
    lead.moved(false, 3.0F, 0.0F);
    expect(!lead.finger(), "a mouse that moves");
    lead.pressed(true);
    lead.pressed(false);
    expect(!lead.finger(), "a mouse that clicks");
}

} // namespace

int main() try {
    aFingerKeepsTheLeadAsThePointerIsPutBack();
    aMouseThatMovesOrClicksTakesTheLead();
    std::printf("pointer_lead: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
