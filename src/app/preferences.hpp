// preferences — what the player chose, as the shell holds it and keeps it: the loaded settings,
// and saving them with a toast when the file cannot be written. The on-screen keyboard's choices
// are also written by opensu-input-method, whose newer ones are taken over rather than overwritten.
// What shows the settings watches `observed`.
#pragma once

#include <functional>
#include <string>

#include "observe/observable.hpp"
#include "settings/settings.hpp"

namespace opensu::app {

class Preferences {
  public:
    /// `onFailure` is told why when a save cannot be written.
    Preferences(settings::Store store, std::function<void(const std::string&)> onFailure)
        : store_{std::move(store)}, onFailure_{std::move(onFailure)}, values_{store_.load()},
          keptKeyboard_{values_.keyboard}, observed_{values_} {
    }

    [[nodiscard]] settings::Settings& values() noexcept {
        return values_;
    }
    [[nodiscard]] const settings::Settings& values() const noexcept {
        return values_;
    }

    /// The settings as last saved, or with the keyboard last adopted, to watch.
    [[nodiscard]] const observe::Observable<settings::Settings>& observed() const noexcept {
        return observed_;
    }

    /// Writes the settings; on failure logs it and reports it, and keeps the old file.
    void save();

    /// Takes the on-screen keyboard another program chose in the settings file since this one last
    /// read or wrote it, unless one chosen here is still to be saved; whether it changed.
    bool adoptKeyboard();

  private:
    settings::Store store_;
    std::function<void(const std::string&)> onFailure_;
    settings::Settings values_;
    /// The on-screen keyboard as the file last had it here.
    input::KeyboardChoice keptKeyboard_;
    observe::Observable<settings::Settings> observed_;
};

} // namespace opensu::app
