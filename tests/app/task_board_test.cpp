// What openSU runs, in plain terms: its session's scopes as named tasks in sections with their CPU
// share and memory between two looks, and every process busiest first.
#include "support/test_main.hpp"
#include "task_board.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using namespace opensu::app;
using opensu::launch::ScopeUse;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

constexpr std::string_view session = "opensu-7";

void scopesAreNamedTasks() {
    const ScopeTask game = scopeKindOf("opensu-7-game-3.scope", session);
    expect(game.kind == ScopeKind::Game && game.section == TaskSection::Games, "a game");
    const ScopeTask browser = scopeKindOf("opensu-7-browser.scope", session);
    expect(browser.kind == ScopeKind::Browser && browser.section == TaskSection::Apps &&
               browser.name == "Web browser",
           "the browser is an app");
    const ScopeTask stage = scopeKindOf("opensu-7-stage.scope", session);
    expect(stage.kind == ScopeKind::Own && stage.section == TaskSection::Services &&
               stage.name == "Game stage",
           "the stage is openSU's own service");
    expect(scopeKindOf("opensu-7-steam.scope", session).kind == ScopeKind::Steam, "Steam");
    const ScopeTask other = scopeKindOf("opensu-7-helper.scope", session);
    expect(other.kind == ScopeKind::Other && other.name == "helper",
           "anything else by its own name");
}

void cpuIsCountedBetweenLooks() {
    const std::vector<ScopeUse> before{
        ScopeUse{.unit = "opensu-7-browser.scope", .cpuMicros = 1'000'000}};
    const std::vector<ScopeUse> now{
        ScopeUse{.unit = "opensu-7-browser.scope", .cpuMicros = 2'000'000, .memoryBytes = 512},
        ScopeUse{.unit = "opensu-7-stage.scope", .cpuMicros = 9'000'000}};
    const std::vector<ScopeTask> tasks =
        scopeTasks(before, now, session, CpuClock{.elapsed = std::chrono::seconds{2}, .cpus = 4});
    expect(tasks.size() == 2, "every scope now");
    expect(tasks[0].cpuPercent > 12.4 && tasks[0].cpuPercent < 12.6 && tasks[0].memoryBytes == 512,
           "one CPU second over two seconds of four CPUs is 12.5%");
    expect(tasks[1].cpuPercent == 0.0, "a scope new since the last look shows none yet");
}

std::string named(std::uint32_t uid) {
    return uid == 0 ? "root" : "player";
}

void processesBusiestFirst() {
    const std::vector<ProcessLook> before{ProcessLook{.pid = 1, .cpuTicks = 0},
                                          ProcessLook{.pid = 2, .cpuTicks = 0}};
    const std::vector<ProcessLook> now{
        ProcessLook{.pid = 1, .name = "init", .uid = 0, .cpuTicks = 10, .residentBytes = 1},
        ProcessLook{.pid = 2, .name = "game", .uid = 1000, .cpuTicks = 100, .residentBytes = 2},
        ProcessLook{.pid = 3, .name = "new", .uid = 1000, .cpuTicks = 500, .residentBytes = 9}};
    const std::vector<ProcessTask> tasks = processTasks(
        before, now, 1000, 100, CpuClock{.elapsed = std::chrono::seconds{1}, .cpus = 1}, named);
    expect(tasks.size() == 3 && tasks[0].name == "game" && tasks[0].cpuPercent > 99.0,
           "the busiest first");
    expect(tasks[0].own && tasks[0].user == "player", "the player's own process");
    expect(tasks[1].name == "init" && !tasks[1].own && tasks[1].user == "root", "another user's");
    expect(tasks[2].name == "new" && tasks[2].cpuPercent == 0.0, "a new one shows no CPU yet");
}

} // namespace

int main() try {
    scopesAreNamedTasks();
    cpuIsCountedBetweenLooks();
    processesBusiestFirst();
    expect(costText(12.4, 0).starts_with("CPU 12% "), "the cost reads as a percentage");
    std::printf("task board: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
