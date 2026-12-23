// The unlock notice: one at a time, each its whole hold, the next only once the last has gone.
#include "ui/unlock_notice.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "support/test_main.hpp"

namespace {

using opensu::ui::UnlockNotice;
using opensu::ui::unlockNoticeHold;
using std::chrono::milliseconds;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

} // namespace

int main() try {
    UnlockNotice notice;
    const UnlockNotice::Clock::time_point start{std::chrono::hours{1}};
    notice.tick(start);
    expect(!notice.visible(start), "nothing is drawn before one comes");
    notice.add({.title = "First", .text = {}, .picture = {}});
    notice.add({.title = "Second", .text = {}, .picture = {}});
    notice.tick(start);
    expect(notice.visible(start) && notice.shown().title == "First", "the first is shown");

    const auto over = start + unlockNoticeHold;
    notice.tick(over - milliseconds{1});
    expect(notice.look(over - milliseconds{1}).alpha == 1.0f, "it holds to its end");
    notice.tick(over);
    notice.tick(over + milliseconds{100});
    expect(notice.shown().title == "First", "it fades out before the next");
    const auto next = over + milliseconds{400};
    notice.tick(next);
    expect(notice.shown().title == "Second", "then the next is shown");
    notice.add({.title = "Third", .text = {}, .picture = {}});
    notice.clear();
    notice.tick(next + milliseconds{1});
    expect(!notice.visible(next + milliseconds{1}), "the game's end drops what waits");
    std::puts("unlock_notice: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
