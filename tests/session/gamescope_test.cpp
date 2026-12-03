// The Gamescope command line that wraps paintedwall in a login session: exact argv, its Wayland
// socket exposed to its children.
#include "session/gamescope.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using paintedwall::session::gamescopeArgs;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

using Args = std::vector<std::string>;

} // namespace

int main() try {
    const auto native = gamescopeArgs("/usr/bin/paintedwall", {"--session"});
    expect(native == Args{"--backend", "drm", "--expose-wayland", "--", "/usr/bin/paintedwall",
                          "--session"},
           "a top-level DRM Gamescope with no size or window flags");

    std::printf("gamescope: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
