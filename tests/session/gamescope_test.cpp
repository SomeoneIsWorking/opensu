// The Gamescope command line that wraps paintedwall: exact argv, with and without a refresh rate,
// its Wayland socket exposed to its children.
#include "session/gamescope.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using paintedwall::display::Output;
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
    const auto withRefresh =
        gamescopeArgs(Output{2560, 1440, 144}, "/usr/bin/paintedwall", {"--x"});
    expect(withRefresh == Args{"-W", "2560", "-H", "1440", "-w", "2560", "-h", "1440", "-r", "144",
                               "-f", "--close-focused-window", "--expose-wayland", "--",
                               "/usr/bin/paintedwall", "--x"},
           "output size, refresh and Painted Wall's command are passed through");

    const auto noRefresh = gamescopeArgs(Output{1920, 1080, 0}, "/usr/bin/paintedwall", {});
    expect(noRefresh == Args{"-W", "1920", "-H", "1080", "-w", "1920", "-h", "1080", "-f",
                             "--close-focused-window", "--expose-wayland", "--",
                             "/usr/bin/paintedwall"},
           "-r is omitted without a refresh rate, and no arguments end at the program");

    const auto negative = gamescopeArgs(Output{1280, 720, -1}, "paintedwall", {"a", "b"});
    expect(negative == Args{"-W", "1280", "-H", "720", "-w", "1280", "-h", "720", "-f",
                            "--close-focused-window", "--expose-wayland", "--", "paintedwall", "a",
                            "b"},
           "a negative refresh rate is omitted");

    const auto native = gamescopeArgs(Output{}, "/usr/bin/paintedwall", {"--session"});
    expect(native == Args{"--backend", "drm", "--expose-wayland", "--", "/usr/bin/paintedwall",
                          "--session"},
           "the native output is a top-level DRM Gamescope with no size or window flags");
    expect(Output{}.native() && !Output{1280, 720, 0}.native(), "only a sized output is nested");

    std::printf("gamescope: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
