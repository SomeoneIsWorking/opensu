// What the player is told when a game is over: a crash by its signal, the runner's load failure
// first, the launch's failure, and nothing alarming for a game that exited or was closed.
#include <csignal>
#include <cstdio>
#include <optional>

#include "game_end.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;

void crashesAreNamedBySignal() {
    expect(app::crashName(128 + SIGSEGV) == "SIGSEGV", "SIGSEGV is named");
    expect(app::crashName(128 + SIGABRT) == "SIGABRT", "SIGABRT is named");
    expect(app::crashName(128 + 40) == "signal 40", "an unnamed signal is numbered");
    for (const int ended : {SIGTERM, SIGKILL, SIGINT, SIGHUP}) {
        expect(app::crashName(128 + ended).empty(), "a signal that ends a game is no crash");
    }
    expect(app::crashName(0).empty() && app::crashName(1).empty(), "an exit is no crash");
}

void noticesSayHowTheGameEnded() {
    const app::EndNotice crashed = app::noticeOf(app::GameEnd{"Metroid", "", 128 + SIGSEGV, ""});
    expect(crashed.text == "Metroid crashed (SIGSEGV)" && crashed.error, "a crash is an error");

    const app::EndNotice failed = app::noticeOf(app::GameEnd{
        .title = "Metroid",
        .failure = "Metroid closed before it showed a window",
        .exitStatus = 2,
        .runnerError = "mGBA cannot load /roms/metroid.gba",
    });
    expect(failed.text == "mGBA cannot load /roms/metroid.gba" && failed.error,
           "the runner's load failure is told instead of the launch's");

    const app::EndNotice refused =
        app::noticeOf(app::GameEnd{"Metroid", "Metroid did not start", std::nullopt, ""});
    expect(refused.text == "Metroid did not start" && refused.error, "a launch failure is told");

    const app::EndNotice exited = app::noticeOf(app::GameEnd{"Metroid", "", 0, ""});
    expect(exited.text == "Metroid closed" && !exited.error, "a clean exit is no error");
    const app::EndNotice closed = app::noticeOf(app::GameEnd{"Metroid", "", std::nullopt, ""});
    expect(closed.text == "Metroid closed" && !closed.error, "a game the player closed neither");
    const app::EndNotice stopped = app::noticeOf(app::GameEnd{"Metroid", "", 128 + SIGTERM, ""});
    expect(!stopped.error, "a game ended by SIGTERM is no crash");
    const app::EndNotice cancelled = app::noticeOf(app::GameEnd{.title = "Metroid",
                                                                .failure = "",
                                                                .exitStatus = std::nullopt,
                                                                .runnerError = "",
                                                                .cancelled = true});
    expect(cancelled.text == "Metroid launch cancelled" && !cancelled.error,
           "a cancelled launch says so, not that the game closed");
    const app::EndNotice lost = app::noticeOf(app::GameEnd{.title = "Metroid",
                                                           .failure = "",
                                                           .exitStatus = 128 + SIGKILL,
                                                           .runnerError = "",
                                                           .closedFor = "its files are gone."});
    expect(lost.text == "Metroid was closed: its files are gone." && lost.error,
           "a game openSU closed itself says why");
}

} // namespace

int main() try {
    crashesAreNamedBySignal();
    noticesSayHowTheGameEnded();
    std::printf("game_end: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
