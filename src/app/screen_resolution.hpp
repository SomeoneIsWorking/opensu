// screen_resolution — the resolution of the screen openSU shows on, in its own session: the row
// Settings › Display has for it, the mode kept for each screen (`settings::Settings::screenModes`)
// and given to it whenever it shows, and the question after a change, which takes a mode the
// player cannot see back by itself. On a desktop the desktop keeps the resolution: no row.
#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"
#include "host/screens.hpp"
#include "interface_size_setting.hpp"
#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class ScreenResolution {
  public:
    using Clock = std::chrono::steady_clock;
    /// How long the question waits before the old mode comes back.
    static constexpr std::chrono::seconds answerWithin{15};

    /// `screens` may be null; `refused` is told why a mode was not taken.
    ScreenResolution(host::Screens* screens, Preferences& preferences,
                     gpu2d::ui::Navigator& navigator,
                     std::function<void(const std::string&)> refused)
        : screens_{screens}, preferences_{preferences}, navigator_{navigator},
          refused_{std::move(refused)} {
    }

    /// openSU shows on `screen` now: gives it the mode kept for it.
    void shownOn(const SizedScreen& screen);
    /// Takes the mode back once the question went unanswered.
    void tick(Clock::time_point now);

    /// The Resolution row as `id`; nothing where openSU does not set it.
    [[nodiscard]] std::optional<ui::SettingsRow> row(std::string id) const;
    /// Moves `step` places among the row's choices and asks whether to keep it.
    void choose(int step, Clock::time_point now);

  private:
    using Mode = std::optional<host::ScreenMode>;

    /// A mode shown and not kept yet.
    struct Trial {
        Mode before;
        Mode shown;
        Clock::time_point until;
        const gpu2d::ui::Screen* question;
    };

    /// Automatic, then the screen's modes.
    [[nodiscard]] std::vector<Mode> offered() const;
    /// The mode in force: the one tried, else the one kept.
    [[nodiscard]] Mode current() const;
    [[nodiscard]] Mode kept() const;
    [[nodiscard]] bool isOpen(const gpu2d::ui::Screen* question) const;
    /// Asks for `mode`; whether it was taken.
    bool give(const Mode& mode);
    void keep();
    void takeBack();

    host::Screens* screens_;
    Preferences& preferences_;
    gpu2d::ui::Navigator& navigator_;
    std::function<void(const std::string&)> refused_;
    SizedScreen screen_;
    /// The shown screen's, as last read.
    std::vector<host::ScreenMode> modes_;
    std::optional<Trial> trial_;
};

} // namespace opensu::app
