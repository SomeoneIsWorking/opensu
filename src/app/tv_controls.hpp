// tv_controls — the TV on the network as the player meets it: its rows on Settings › Display
// (connect with the code it shows, show this machine on it, whether that happens by itself and
// whether the volume buttons are the TV's), and what the "TV to this device" action and the volume
// buttons do. The TV itself is `tv::Television`.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "display/panel.hpp"
#include "gpu2d/ui/navigator.hpp"
#include "input/shortcuts.hpp"
#include "preferences.hpp"
#include "tv/television.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class TvControls {
  public:
    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// The rows changed.
        std::function<void()> changed;
        /// Opens the on-screen keyboard on the field in focus.
        std::function<void()> openKeyboard;
    };

    /// `television` may be null: no rows, and nothing is done.
    TvControls(tv::Television* television, Preferences& preferences,
               gpu2d::ui::Navigator& navigator, Hooks hooks)
        : television_{television}, preferences_{preferences}, navigator_{navigator},
          hooks_{std::move(hooks)} {
    }

    /// openSU shows on `screen` now; null for none.
    void shownOn(const display::DrmScreen* screen);
    /// Tells what the TV answered and asks its code. Each turn of the loop.
    void tick();
    /// Looks for TVs, as the page opens.
    void read();

    [[nodiscard]] std::vector<ui::SettingsRow> rows() const;
    /// Whether `id` is one of `rows`.
    [[nodiscard]] static bool owns(std::string_view id);
    void run(const std::string& id, int step);

    /// Has the TV show this machine; empty when asked, else why not.
    [[nodiscard]] std::string show();
    /// Does a volume action on the TV; false when it is not the TV's to do.
    [[nodiscard]] bool volume(input::Action action);

  private:
    /// The TV's input this machine is in; 0 when nothing says.
    [[nodiscard]] int input() const;
    void askCode(const std::string& tv);
    void closeCode();

    tv::Television* television_;
    Preferences& preferences_;
    gpu2d::ui::Navigator& navigator_;
    Hooks hooks_;
    /// The TV's state as last looked at.
    tv::Television::State seen_;
    std::string pairingWith_;
    std::string code_;
    /// openSU shows on an external screen, and the input its cable is in.
    bool onTv_{false};
    int cableInput_{0};
};

} // namespace opensu::app
