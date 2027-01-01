// The Gamescope command line that wraps opensu in a login session: exact argv, its Wayland
// socket exposed to its children.
#include "session/gamescope.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using opensu::session::gamescopeArgs;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

using Args = std::vector<std::string>;

} // namespace

int main() try {
    const auto native = gamescopeArgs("/usr/bin/opensu", {"--session"});
    expect(native == Args{"--backend", "drm", "--expose-wayland", "--screen-follows-output",
                          "--default-touch-mode", "4", "--", "/usr/bin/opensu", "--session"},
           "a top-level DRM Gamescope of the screen's own size, whichever screen that is, with "
           "touches passed on");

    std::printf("gamescope: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
