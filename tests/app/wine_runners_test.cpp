// A hidden run's WineRunners reads what is installed and starts nothing: no scheduled check while
// GOG is signed in and GE-Proton is kept current, and Check now and Test are refused. A check
// waiting on GE-Proton's release when the runners go is ended by its stop, not by the answer.
#include "wine_runners.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>

#include "host_services.hpp"
#include "support/loopback_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

app::WineRunners::Hooks signedIn() {
    return app::WineRunners::Hooks{.say =
                                       [](const std::string&, bool) {
                                       },
                                   .changed =
                                       [] {
                                       },
                                   .wanted =
                                       [] {
                                           return true;
                                       },
                                   .keepCurrent =
                                       [] {
                                           return true;
                                       },
                                   .inUse =
                                       [] {
                                           return app::WineRunners::InUse{};
                                       },
                                   .gameRunning =
                                       [] {
                                           return false;
                                       }};
}

/// Waits for the start-up measuring to end, so `busy` tells only of a check.
void settle(const app::WineRunners& runners) {
    while (runners.busy()) {
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
}

} // namespace

int main() try {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "wine_runners"};
    // Nothing listens on the discard port, should a check start after all.
    std::filesystem::create_directories(scratch.path() / "wine" / "umu-launcher" / "1.4.4" / "umu");
    std::ofstream{scratch.path() / "wine" / "umu-launcher" / "1.4.4" / "umu" / "umu-run"} << "umu";
    app::WineRunners hidden{
        scratch.path(), {}, "http://127.0.0.1:9/release.json", true, signedIn()};
    int told = 0;
    const observe::Subscription watch =
        hidden.observed().subscribe([&told](const app::WineRunners::Standing&) {
            ++told;
        });
    settle(hidden);
    hidden.service(app::WineRunners::Clock::now());
    hidden.service(app::WineRunners::Clock::now());
    const app::WineRunners::Look& look = hidden.observed().get().look;
    expect(told == 1 && look.umu && look.umu->name == "umu-launcher 1.4.4",
           "what was measured is told once, on the loop");
    expect(!hidden.busy(), "a hidden run starts no check");
    expect(hidden.checkNow() == app::hiddenRunRefusal, "Check now is refused in a hidden run");
    expect(hidden.test("GE-Proton", {"env", "true"}) == app::hiddenRunRefusal,
           "the runner test is refused in a hidden run");
    hidden.service(app::WineRunners::Clock::now());
    expect(!look.checking && look.lastCheck.empty(), "nothing was checked");

    std::atomic<bool> asked{false};
    test::LoopbackServer release{[&asked](const lucent::http::Request&) {
        asked = true;
        std::this_thread::sleep_for(std::chrono::seconds{5});
        return test::reply(200, "{}");
    }};
    const test::ScratchDir shown{OPENSU_TEST_SCRATCH, "wine_runners_shown"};
    auto runners = std::make_unique<app::WineRunners>(
        shown.path(), std::filesystem::path{}, release.base() + "/release.json", false, signedIn());
    settle(*runners);
    expect(runners->checkNow().empty(), "Check now starts a check in a shown run");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{5};
    while (!asked && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
    expect(asked, "the check asks for GE-Proton's release");
    expect(!runners->checkNow().empty(), "a second Check now is refused while one runs");
    expect(runners->fetch().empty(), "a game that needs Wine joins the running check");
    const auto begun = std::chrono::steady_clock::now();
    runners.reset();
    expect(std::chrono::steady_clock::now() - begun < std::chrono::seconds{1},
           "the runners go at once, the check's request ended by its stop");

    test::LoopbackServer broken{[](const lucent::http::Request&) {
        std::this_thread::sleep_for(std::chrono::milliseconds{300});
        return test::reply(500, "");
    }};
    const test::ScratchDir scheduled{OPENSU_TEST_SCRATCH, "wine_runners_scheduled"};
    app::WineRunners background{
        scheduled.path(), {}, broken.base() + "/release.json", false, signedIn()};
    settle(background);
    background.service(app::WineRunners::Clock::now());
    expect(background.busy() && background.fetch().empty(),
           "Get Wine joins the check openSU started by itself");
    // Read as it comes: umu-launcher's own end may follow it in the same check.
    std::optional<app::WineRunners::Finished> failed;
    while (!failed && background.busy()) {
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
        failed = background.lastFinished();
    }
    expect(failed && failed->outcome == app::WineRunners::Finished::Outcome::Failed,
           "its failure is then told, as the player waits for it");

    std::puts("wine_runners: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
