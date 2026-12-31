// The Wi-Fi's scans during remote play: held once a stream starts, held again for a network joined
// meanwhile, and always given back.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "link_keeper.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu;
using namespace std::chrono_literals;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

class FakeHelper final : public host::RootHelper {
  public:
    bool installed() const override {
        return isInstalled;
    }
    bool runs() const override {
        return isInstalled;
    }
    std::string version() const override {
        return "test";
    }
    std::string installBlocker() const override {
        return {};
    }
    host::RootStep stage() override {
        return {};
    }
    host::InstallResult install() override {
        return {};
    }
    std::string ringLights(std::uint32_t /*rgb*/) override {
        return {};
    }
    std::string power(const std::string& /*profile*/, int /*watts*/,
                      std::optional<int> /*most*/) override {
        return {};
    }
    std::string rainbow(int /*level*/) override {
        return {};
    }
    std::string remoteLogins(bool /*allowed*/) override {
        return {};
    }
    std::string wifiScans(bool allowed) override {
        const std::lock_guard lock{mutex_};
        scans_.push_back(allowed);
        return {};
    }

    [[nodiscard]] std::vector<bool> scans() const {
        const std::lock_guard lock{mutex_};
        return scans_;
    }

    bool isInstalled{true};

  private:
    mutable std::mutex mutex_;
    std::vector<bool> scans_;
};

/// Turns the loop, a second at a time, until the helper was asked `count` times.
bool asked(app::LinkKeeper& keeper, const FakeHelper& helper,
           app::LinkKeeper::Clock::time_point& now, std::size_t count) {
    for (int turn = 0; turn < 1000 && helper.scans().size() < count; ++turn) {
        now += 1s;
        keeper.service(now);
        std::this_thread::sleep_for(1ms);
    }
    return helper.scans().size() == count;
}

void aStreamHoldsTheScansAndGivesThemBack() {
    FakeHelper helper;
    bool streams = false;
    bool steady = true;
    app::LinkKeeper::Clock::time_point now{1h};
    {
        app::LinkKeeper keeper{&helper, app::LinkKeeper::Hooks{.streams =
                                                                   [&streams] {
                                                                       return streams;
                                                                   },
                                                               .steady =
                                                                   [&steady] {
                                                                       return steady;
                                                                   }}};
        expect(asked(keeper, helper, now, 1) && helper.scans().back(),
               "scans an openSU that died left off come back");
        streams = true;
        expect(asked(keeper, helper, now, 2) && !helper.scans().back(), "a stream holds them");
        const auto held = now;
        expect(asked(keeper, helper, now, 3) && !helper.scans().back() && now - held >= 1min,
               "and holds them again later, for a network joined meanwhile");
        streams = false;
        expect(asked(keeper, helper, now, 4) && helper.scans().back(), "its end gives them back");
        streams = true;
        expect(asked(keeper, helper, now, 5), "the next stream holds them");
        steady = false;
        expect(asked(keeper, helper, now, 6) && helper.scans().back(),
               "turned off in Settings they come back during the stream");
        steady = true;
        expect(asked(keeper, helper, now, 7) && !helper.scans().back(),
               "and on again they are held");
    }
    expect(helper.scans().back(), "closing openSU in a stream gives them back");
}

void nothingIsAskedWithoutTheHelper() {
    FakeHelper helper;
    helper.isInstalled = false;
    app::LinkKeeper::Clock::time_point now{1h};
    bool streams = true;
    app::LinkKeeper keeper{&helper, app::LinkKeeper::Hooks{.streams =
                                                               [&streams] {
                                                                   return streams;
                                                               },
                                                           .steady =
                                                               [] {
                                                                   return true;
                                                               }}};
    for (int turn = 0; turn < 5; ++turn) {
        now += 1s;
        keeper.service(now);
    }
    expect(helper.scans().empty(), "a helper that is not this openSU's is left alone");
    expect(!keeper.missedHelper(), "the helper is not asked for during the stream");
    streams = false;
    now += 1s;
    keeper.service(now);
    expect(keeper.missedHelper(), "but once it is over");
    streams = true;
    helper.isInstalled = true;
    expect(asked(keeper, helper, now, 1) && !helper.scans().back(),
           "once installed it holds the scans of the stream that plays");
}

} // namespace

int main() try {
    aStreamHoldsTheScansAndGivesThemBack();
    nothingIsAskedWithoutTheHelper();
    std::puts("link_keeper: all checks passed");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
