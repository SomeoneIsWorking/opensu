// The window's close hides it while the device hosts games and something brings it back, and ends
// openSU otherwise.
#include "window_away.hpp"

#include <cstdio>
#include <string>

namespace {

using opensu::app::ShellSession;
using opensu::app::WindowAway;

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

class FakeSession final : public ShellSession {
  public:
    FakeSession(bool hides, bool bringsBack) : hides_{hides}, bringsBack_{bringsBack} {
    }
    opensu::launch::GameWindows* gameWindows() noexcept override {
        return nullptr;
    }
    void hideSteamWindows(bool /*hides*/) override {
    }
    void service() override {
    }
    std::unique_ptr<opensu::display::FocusSource> focusSource() override {
        return nullptr;
    }
    bool coversMonitor() const noexcept override {
        return false;
    }
    bool hidesWindow() const noexcept override {
        return hides_;
    }
    bool bringsWindowBack() const noexcept override {
        return bringsBack_;
    }
    void hideWindow(SDL_Window* /*shell*/, bool hidden) override {
        hidden_ = hidden;
    }
    std::optional<opensu::display::GameDisplaySource> stageDisplay() const override {
        return std::nullopt;
    }
    bool hidden_{false};

  private:
    bool hides_;
    bool bringsBack_;
};

// No such icon, so no desktop's tray is touched: a session that needs the tray has none.
constexpr const char* noIcon = "no-such-icon.svg";

} // namespace

int main() {
    {
        FakeSession dock{true, true};
        WindowAway away{noIcon, dock, nullptr};
        check(!away.service(false, true), "nothing asked goes on");
        check(!away.service(true, true) && dock.hidden_, "closing hides while hosting");
    }
    {
        FakeSession dock{true, true};
        WindowAway away{noIcon, dock, nullptr};
        check(away.service(true, false) && !dock.hidden_, "closing ends it with hosting off");
    }
    {
        FakeSession noTray{true, false};
        WindowAway away{noIcon, noTray, nullptr};
        check(away.service(true, true) && !noTray.hidden_,
              "closing ends it where nothing brings it back");
    }
    {
        FakeSession own{false, false};
        WindowAway away{noIcon, own, nullptr};
        check(away.service(true, true), "a session of its own ends");
    }
    return failures == 0 ? 0 : 1;
}
