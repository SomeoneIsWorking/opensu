// The notices: one at a time, each its whole hold, the next only once the last has gone, and one
// for each subject.
#include "ui/notice.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "support/test_main.hpp"

namespace {

using opensu::ui::noticeHold;
using opensu::ui::Notices;
using std::chrono::milliseconds;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

} // namespace

int main() try {
    Notices notice;
    const Notices::Clock::time_point start{std::chrono::hours{1}};
    notice.tick(start);
    expect(!notice.visible(start), "nothing is drawn before one comes");
    notice.add({.title = "First"});
    notice.add({.title = "Second"});
    notice.tick(start);
    expect(notice.visible(start) && notice.shown().title == "First", "the first is shown");

    const auto over = start + noticeHold;
    notice.tick(over - milliseconds{1});
    expect(notice.look(over - milliseconds{1}).alpha == 1.0f, "it holds to its end");
    notice.tick(over);
    notice.tick(over + milliseconds{100});
    expect(notice.shown().title == "First", "it fades out before the next");
    const auto next = over + milliseconds{400};
    notice.tick(next);
    expect(notice.shown().title == "Second", "then the next is shown");

    notice.add({.title = "Robin", .text = "hi", .subject = "robin"});
    notice.add({.title = "Robin", .text = "are you there", .subject = "robin"});
    const auto robin = next + noticeHold + milliseconds{400};
    notice.tick(next + noticeHold);
    notice.tick(robin);
    expect(notice.shown().text == "are you there", "messages in a row are one");
    notice.add({.title = "Robin", .text = "hello?", .subject = "robin"});
    notice.tick(robin + noticeHold - milliseconds{1});
    notice.tick(robin + noticeHold);
    expect(notice.shown().text == "hello?" && notice.look(robin + noticeHold).alpha == 1.0f,
           "a further one takes its place and holds anew");
    notice.drop("robin");
    notice.tick(robin + noticeHold + milliseconds{1});
    const auto gone = robin + noticeHold + milliseconds{400};
    notice.tick(gone);
    expect(!notice.visible(gone), "one read elsewhere goes");
    std::puts("notice: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
