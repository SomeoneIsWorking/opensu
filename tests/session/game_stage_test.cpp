// The stage's report: what the keeper writes is what the shell reads back, and a missing or
// partial report is no display.
#include "session/game_stage.hpp"
#include "support/test_main.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <unistd.h>

namespace {

namespace fs = std::filesystem;
using opensu::session::readStageReport;
using opensu::session::writeStageReport;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

} // namespace

int main() try {
    const fs::path dir = fs::path{OPENSU_TEST_SCRATCH} / "game-stage";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path report = dir / "report";

    expect(!readStageReport(report), "no report is no display");

    const opensu::display::GameDisplay display{
        .x11Display = ":3", .waylandDisplay = "gamescope-1", .eiSocket = "gamescope-1-ei"};
    expect(writeStageReport(report, display), "the keeper writes its report");
    expect(readStageReport(report) == display, "the report reads back as written");

    std::ofstream{report, std::ios::trunc} << "DISPLAY=:3\n";
    expect(!readStageReport(report), "a report without the Wayland socket is no display");

    expect(display.environment() ==
               std::vector<std::string>{
                   "DISPLAY=:3", "QT_QPA_PLATFORM=xcb;wayland", "WAYLAND_DISPLAY=gamescope-1",
                   "GAMESCOPE_WAYLAND_DISPLAY=gamescope-1", "LIBEI_SOCKET=gamescope-1-ei"},
           "a program on the stage is given its display, Qt's X11, both Wayland names and libei");

    // 999999999 is above any pid_max, so no openSU runs as it; this process does.
    const fs::path left = dir / "opensu-999999999-stage";
    const fs::path own = dir / ("opensu-" + std::to_string(::getpid()) + "-stage");
    const fs::path other = dir / "steam-999999999-stage";
    for (const fs::path& file : {left, own, other}) {
        std::ofstream{file} << "DISPLAY=:3\n";
    }
    {
        // A Gamescope that cannot run is given up long before the wait is over.
        const auto start = std::chrono::steady_clock::now();
        opensu::session::GameStage broken{{.session = "opensu-" + std::to_string(::getpid()),
                                           .gamescope = "/bin/false",
                                           .logDir = dir,
                                           .runtimeDir = dir / "none",
                                           .containment = opensu::launch::Containment::keeper,
                                           .output = {.width = 640, .height = 480},
                                           .restarts = {}}};
        expect(!broken.waitForDisplay(std::chrono::seconds{60}) &&
                   std::chrono::steady_clock::now() - start < std::chrono::seconds{20},
               "a stage that keeps ending is not waited for");
    }

    expect(opensu::session::removeLeftReports(dir) == 1, "one report was left by a dead openSU");
    expect(!fs::exists(left), "a dead openSU's report goes");
    expect(fs::exists(own) && fs::exists(other), "a live openSU's report and others stay");

    fs::remove_all(dir);
    std::printf("game_stage: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
