// ring_light_settings — Settings › Devices › Controllers' stick lights where the handheld has them
// (`device::RingLights`): left as the system set them, off, or one of a palette of colours at a
// brightness, saved in `settings::Settings::ringLightColour` and `ringLightBrightness` and set on
// the lights, as the saved choice is at start. Where the kernel's files carry no colour (the ROG
// Ally's older driver) the colour and its brightness go through the root helper
// (`host::RootHelper`), the brightness folded into the colour; until the helper is installed only
// off is offered. On an Ally, Rainbow, the controller's own, is offered whenever this openSU's
// helper is in place, whatever the files carry; a missing or older helper has a row that
// starts its install (`Hooks::allowColours`). Without the lights it has no rows and sets nothing.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "device/ring_lights.hpp"
#include "host/root_helper.hpp"
#include "observe/observable.hpp"
#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class RingLightSettings {
  public:
    struct Hooks {
        /// Says why setting the lights failed.
        std::function<void(const std::string& why)> refused;
        /// Starts installing the helper (`rootHelperWords`).
        std::function<void()> allowColours;
    };

    /// How the root helper stands.
    struct Helper {
        bool runs{false};
        /// This openSU's own version.
        bool installed{false};

        bool operator==(const Helper&) const = default;
    };

    /// Sets the saved choice on `lights`; `helper`, null where there is none, outlives it.
    RingLightSettings(Preferences& preferences, std::optional<device::RingLights> lights,
                      host::RootHelper* helper, Hooks hooks);

    /// The rows: the colour, for a colour its brightness, and the helper's install where it is
    /// needed and missing.
    [[nodiscard]] std::vector<ui::SettingsRow> rows() const;
    [[nodiscard]] static bool owns(const std::string& id);
    /// Steps the colour, or starts the helper's install.
    void run(const std::string& id, int step);
    /// Sets the brightness, in percent.
    void setLevel(const std::string& id, int level);
    /// Sets the saved choice on the lights, as after a change made outside its rows or once the
    /// helper is installed.
    void applySaved();
    /// Turns the lights off whatever is chosen, or gives them back as they were; choices made
    /// meanwhile show then.
    void setDark(bool dark);
    /// The helper as of the last `applySaved`, to watch.
    [[nodiscard]] const observe::Observable<Helper>& helper() const noexcept {
        return found_;
    }

  private:
    /// Whether the helper carries the colour, the kernel's files cannot.
    [[nodiscard]] bool throughHelper() const;
    /// Whether a colour can be set now.
    [[nodiscard]] bool colourful() const;
    /// Whether the controller's rainbow can be set now: an Ally's, with this openSU's helper
    /// in place.
    [[nodiscard]] bool rainbow() const;

    Preferences& preferences_;
    std::optional<device::RingLights> lights_;
    host::RootHelper* helper_;
    observe::Observable<Helper> found_;
    bool dark_{false};
    /// The lights' brightness from before they went dark.
    std::optional<int> levelBefore_;
    Hooks hooks_;
};

} // namespace opensu::app
