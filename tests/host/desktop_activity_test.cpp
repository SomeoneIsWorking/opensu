// Telling the desktop of pad input: only when pads were used since the last word, at most once per
// tellEvery.
#include "host/desktop_activity.hpp"

#include <cstdio>
#include <cstdlib>

#include "support/test_main.hpp"

namespace {

using opensu::host::DesktopActivity;
using Clock = DesktopActivity::Clock;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

class CountedActivity final : public DesktopActivity {
  public:
    int told{0};

  private:
    void tell() override {
        ++told;
    }
};

void tellsPadInputPaced() {
    CountedActivity activity;
    const Clock::time_point start{};
    activity.follow(0, start);
    expect(activity.told == 0, "no pad input, nothing to tell");
    activity.follow(1, start);
    expect(activity.told == 1, "the first pad press is told at once");
    activity.follow(2, start + DesktopActivity::tellEvery / 2);
    expect(activity.told == 1, "presses inside tellEvery wait");
    activity.follow(2, start + DesktopActivity::tellEvery);
    expect(activity.told == 2, "a waiting press is told once tellEvery has passed");
    activity.follow(2, start + 3 * DesktopActivity::tellEvery);
    expect(activity.told == 2, "no new press, nothing told");
    activity.follow(3, start + 3 * DesktopActivity::tellEvery);
    expect(activity.told == 3, "a press after a quiet spell is told at once");
}

} // namespace

int main() try {
    tellsPadInputPaced();
    std::puts("desktop_activity: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
