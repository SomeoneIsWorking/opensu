// plugin_service — the plugins as the shell runs them: which ones run (a bundled plugin unless
// the player turned it off; a plugin the player added only once its exact permissions were
// accepted), the program plugins' part in the library, the refreshes asked of them when the library
// changes or a game ends, and their play time merged into the library. Off the loop the plugins run
// on their own threads; this hands the loop what they reported.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "config/config.hpp"
#include "library/game.hpp"
#include "library/play_time.hpp"
#include "observe/observable.hpp"
#include "plugin/plugin_host.hpp"
#include "preferences.hpp"

namespace opensu::app {

class PluginService {
  public:
    struct Hooks {
        /// Tells the player something; `error` marks a failure.
        std::function<void(const std::string& text, bool error)> say;
        /// The play time of some game changed: apply it and show it.
        std::function<void()> playTimeChanged;
        /// Program plugins were turned on or off: the catalog has other providers now.
        std::function<void()> programsChanged;
    };

    /// While `active` (plugins are on), reads every plugin and starts the ones that are on.
    /// Inactive, no plugin folder is read and nothing runs.
    PluginService(const config::Config& environment, Preferences& preferences, bool active,
                  Hooks hooks);

    /// Turns plugins on or off as a whole: on reads them and starts the ones that are on, off
    /// stops every plugin and drops their play time.
    void setActive(bool active);
    [[nodiscard]] bool active() const noexcept {
        return host_ != nullptr;
    }

    /// Reads the plugins again after a folder of one came, changed or went, and starts the ones
    /// that are on.
    void reread();

    /// Asks the running plugins to read again for `games`.
    void request(const std::vector<library::Game>& games);
    /// Takes what the plugins reported and tells the hooks. Main loop only.
    void service();
    /// Gives the ROM games in `games` the play time the plugins report.
    void apply(std::vector<library::Game>& games) const {
        reports_.apply(games);
    }

    /// The program plugins that are on, which list, install and start their games.
    [[nodiscard]] const plugin::program::Programs& programs() const noexcept {
        return programs_;
    }
    /// Takes how each program plugin's listing went, and tells the player of one that failed.
    void listed(const library::CatalogSnapshot& snapshot);

    /// Every plugin read; none while inactive.
    [[nodiscard]] const std::vector<plugin::PluginInfo>& plugins() const noexcept {
        return plugins_.get();
    }
    /// `plugins`, to watch; whether each is on is the preferences'.
    [[nodiscard]] const observe::Observable<std::vector<plugin::PluginInfo>>&
    observed() const noexcept {
        return plugins_;
    }
    /// Whether the player has `info` on.
    [[nodiscard]] bool enabled(const plugin::PluginInfo& info) const;
    /// Whether `info` is a plugin the player added whose permissions were not accepted as they are.
    [[nodiscard]] bool needsConsent(const plugin::PluginInfo& info) const;
    /// Turns the plugin with `id` on, its permissions accepted, or off; keeps the choice.
    void setEnabled(const std::string& id, bool on);

  private:
    void startChosen();
    /// Takes the plugins as the host has them now.
    void publish();

    plugin::PluginHost::Locations locations_;
    Preferences& preferences_;
    Hooks hooks_;
    observe::Observable<std::vector<plugin::PluginInfo>> plugins_;
    /// Its sources outlive every game listed from them.
    plugin::program::Programs programs_;
    std::unique_ptr<plugin::PluginHost> host_;
    library::PlayTimeReports reports_;
    /// A plugin was turned off since the last `service`: its play time and state changed.
    bool turnedOff_{false};
};

} // namespace opensu::app
