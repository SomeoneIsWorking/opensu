// gogdl's install log (1.3.1, dl/progressbar.py), on '[%(name)s] %(levelname)s: %(message)s'.
#include "library/install_log.hpp"
#include "support/test_main.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace {

using opensu::library::InstallProgress;
using opensu::library::install_log::loggedError;
using opensu::library::install_log::Meter;
using opensu::library::install_log::progress;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

void testProgress() {
    expect(progress("[PROGRESS] INFO: = Progress: 12.34 505/4096, Running for: 00:00:10, "
                    "ETA: 00:01:11") == 0.1234,
           "a progress line is its percentage");
    expect(progress("[PROGRESS] INFO: = Progress: 0.00 0/4096, Running for: 00:00:00, "
                    "ETA: 00:00:00") == 0.0,
           "the first line is zero");
    expect(!progress("[PROGRESS] INFO: = Downloaded: 1.00 MiB, Written: 1.00 MiB"),
           "the downloaded line is not progress");
    expect(!progress("[PROGRESS] INFO: = Progress: soon "), "a damaged line is not progress");
    expect(!progress("[PROGRESS] INFO: = Progress: 12.34"), "a number alone is not progress");
    expect(!progress(""), "an empty line is not progress");
}

void testMeter() {
    constexpr std::uint64_t mebibyte = 1024ULL * 1024ULL;
    Meter gogdl;
    expect(!gogdl.read("[PROGRESS] INFO: + Download\t- 2.00 MiB/s (raw)"),
           "a rate alone is no progress yet");
    const std::optional<InstallProgress> begun =
        gogdl.read("[PROGRESS] INFO: = Progress: 0.00 0/20, Running for: 00:00:00, ETA: 00:00:00");
    expect(begun && !begun->transfer.secondsLeft, "nothing done yet, no time left is known");
    const std::optional<InstallProgress> bytes =
        gogdl.read("[PROGRESS] INFO: = Progress: 25.00 5/20, Running for: 00:00:01, ETA: 00:00:03");
    expect(bytes && bytes->transfer.done == 5 && bytes->transfer.total == 20 &&
               bytes->transfer.secondsLeft == 3,
           "the progress line carries the bytes");
    const std::optional<InstallProgress> paced =
        gogdl.read("[PROGRESS] INFO: + Download\t- 2.00 MiB/s (raw) / 4.00 MiB/s (decompressed)");
    expect(paced && paced->transfer.perSecond == 2 * mebibyte, "the download line is the rate");
    expect(!gogdl.read("[cli] INFO: Checking"), "another line adds nothing");
}

void testLoggedError() {
    expect(loggedError("[cli] ERROR: Login failed! Cannot continue with download process.") ==
               "Login failed! Cannot continue with download process.",
           "an error line is the reason");
    expect(loggedError("[MAIN] ERROR: No builds found \r") == "No builds found",
           "a trailing carriage return and spaces are dropped");
    expect(loggedError("[cli] CRITICAL: Installation cannot proceed, exiting.") ==
               "Installation cannot proceed, exiting.",
           "a critical line is the reason");
    expect(!loggedError("[cli] INFO: Install size: 2048.00 MiB"), "an info line is no failure");
    expect(!loggedError("The ERROR: word alone"), "text mentioning an error is no failure");
}

} // namespace

int main() try {
    testProgress();
    testMeter();
    testLoggedError();
    std::printf("install_log: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
