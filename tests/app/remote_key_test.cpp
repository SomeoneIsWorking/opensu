// A television's keys: the remote's OK is told from a keyboard's Enter, though SDL gives both one
// scancode on Android.
#include <cstdio>

#include "remote_key.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::app::androidDpadCentre;
using opensu::app::RemoteKey;
using opensu::app::remoteKeyOf;
using opensu::test::expect;

void theCentreIsOk() {
    expect(remoteKeyOf(SDL_SCANCODE_RETURN, androidDpadCentre, true) == RemoteKey::Ok,
           "SDL's Return with Android's D-pad centre in it is OK");
    expect(remoteKeyOf(SDL_SCANCODE_SELECT, 353, false) == RemoteKey::Ok, "Select is OK");
}

void aKeyboardsEnterIsNot() {
    expect(remoteKeyOf(SDL_SCANCODE_RETURN, 66, true) == RemoteKey::None,
           "Android's Enter is a keyboard's");
    expect(remoteKeyOf(SDL_SCANCODE_I, androidDpadCentre, false) == RemoteKey::None,
           "Android's code says nothing elsewhere: it is Linux's I");
}

void arrowsAndBackAreEithers() {
    for (const SDL_Scancode key : {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT,
                                   SDL_SCANCODE_RIGHT, SDL_SCANCODE_AC_BACK}) {
        expect(remoteKeyOf(key, 0, true) == RemoteKey::Shared, "a remote and a keyboard have it");
    }
    expect(remoteKeyOf(SDL_SCANCODE_MENU, 82, true) == RemoteKey::Menu, "Menu is the remote's");
}

} // namespace

int main() try {
    theCentreIsOk();
    aKeyboardsEnterIsNot();
    arrowsAndBackAreEithers();
    std::printf("remote_key: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
