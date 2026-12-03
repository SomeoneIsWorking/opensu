// The stage's report: what the keeper writes is what the shell reads back, and a missing or
// partial report is no display.
#include "session/game_stage.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
using paintedwall::session::readStageReport;
using paintedwall::session::writeStageReport;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

} // namespace

int main() try {
    const fs::path dir = fs::path{PAINTEDWALL_TEST_SCRATCH} / "game-stage";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path report = dir / "report";

    expect(!readStageReport(report), "no report is no display");

    const paintedwall::display::GameDisplay display{
        .x11Display = ":3", .waylandDisplay = "gamescope-1", .eiSocket = "gamescope-1-ei"};
    expect(writeStageReport(report, display), "the keeper writes its report");
    expect(readStageReport(report) == display, "the report reads back as written");

    std::ofstream{report, std::ios::trunc} << "DISPLAY=:3\n";
    expect(!readStageReport(report), "a report without the Wayland socket is no display");

    expect(display.environment() ==
               std::vector<std::string>{"DISPLAY=:3", "WAYLAND_DISPLAY=gamescope-1",
                                        "GAMESCOPE_WAYLAND_DISPLAY=gamescope-1",
                                        "LIBEI_SOCKET=gamescope-1-ei"},
           "a program on the stage is given its display, both Wayland names and libei");

    fs::remove_all(dir);
    std::printf("game_stage: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
