// desktop_activity — telling the desktop the player is there when they play with a device it does
// not watch (a pad), so it does not dim or lock the screen under them: the screen saver service's
// SimulateUserActivity on Linux, at most once per `tellEvery`.
#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>

namespace opensu::host {

class DesktopActivity {
  public:
    /// The longest the desktop may go untold of pad input; well below any dim delay it offers.
    static constexpr std::chrono::seconds tellEvery{20};

    using Clock = std::chrono::steady_clock;

    DesktopActivity() = default;
    virtual ~DesktopActivity() = default;
    DesktopActivity(const DesktopActivity&) = delete;
    DesktopActivity& operator=(const DesktopActivity&) = delete;
    DesktopActivity(DesktopActivity&&) = delete;
    DesktopActivity& operator=(DesktopActivity&&) = delete;

    /// Tells the desktop when `padInputs` (`input::LastDevice::padInputs`) moved since it was last
    /// told and `tellEvery` has passed by `now`. Inline: the shell calls it on every platform, and
    /// only Linux builds this module's library.
    void follow(std::uint64_t padInputs, Clock::time_point now) {
        if (padInputs == toldInputs_ || (toldAt_ && now - *toldAt_ < tellEvery)) {
            return;
        }
        toldInputs_ = padInputs;
        toldAt_ = now;
        tell();
    }

  private:
    /// Says the player is there, without waiting for an answer.
    virtual void tell() = 0;

    std::uint64_t toldInputs_{0};
    std::optional<Clock::time_point> toldAt_;
};

/// `org.freedesktop.ScreenSaver.SimulateUserActivity` on the session bus; in KDE Plasma KWin
/// serves it and starts every idle timer over. Throws std::runtime_error without a session bus.
[[nodiscard]] std::unique_ptr<DesktopActivity> makeScreenSaverActivity();

} // namespace opensu::host
