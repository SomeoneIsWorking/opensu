// integrations_in_force — the one owner of which integrations and which Steam mode are in force:
// the player's choices from the preferences under `settings::Integrations::inForce`, among the
// Steam modes this build's client has (`steam::clientModes`), what each consumer is given of them
// (the catalog's stores, the Steam client's mode), and a new choice kept. Everything that starts,
// reads or shows an integration asks this, nothing else.
#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "library/catalog.hpp"
#include "observe/observable.hpp"
#include "preferences.hpp"
#include "settings/integrations.hpp"
#include "steam/client.hpp"

namespace opensu::app {

class IntegrationsInForce {
  public:
    /// `loginSession` is openSU running as the login session (`--session`). Settings that
    /// never chose how Steam comes, with Steam off or with no Steam client installed here
    /// (`steamInstalled`), take Steam through fumarole and keep it when `fumaroleInUse` (it has
    /// installs or an account), so fumarole's games stay listed and install through it.
    /// `fumaroleCarried`: this package has a fumarole of its own (`Config::fumarole`).
    IntegrationsInForce(Preferences& preferences, bool loginSession,
                        const std::function<bool()>& fumaroleInUse,
                        const std::function<bool()>& steamInstalled, bool fumaroleCarried);

    [[nodiscard]] const settings::Integrations& current() const noexcept {
        return current_.get();
    }
    /// What is in force, to watch.
    [[nodiscard]] const observe::Observable<settings::Integrations>& observed() const noexcept {
        return current_;
    }
    /// The choices as saved.
    [[nodiscard]] const settings::IntegrationChoices& choices() const noexcept {
        return preferences_.values().integrations;
    }
    [[nodiscard]] bool loginSession() const noexcept {
        return loginSession_;
    }
    /// Whether Steam can be added here: this build has a Steam client to run, or its own fumarole.
    [[nodiscard]] bool steamOffered() const noexcept {
        return !built_.empty() || fumaroleCarried_;
    }
    /// The Steam modes the player can pick here.
    [[nodiscard]] std::vector<settings::SteamMode> modesOffered() const {
        return settings::Integrations::modesOffered(loginSession_, built_);
    }
    /// What `choices` would put in force, for showing an edit before it is kept.
    [[nodiscard]] settings::Integrations
    preview(const settings::IntegrationChoices& choices) const {
        return settings::Integrations::inForce(choices, loginSession_, built_);
    }

    /// Keeps `choices` and puts them in force; true when what is in force changed.
    bool choose(const settings::IntegrationChoices& choices);

    /// The stores the catalog reads.
    [[nodiscard]] library::CatalogStores catalogStores() const noexcept;
    /// The mode the Steam client runs in, or nothing while Steam is off.
    [[nodiscard]] std::optional<steam::Client::Mode> steamMode() const noexcept;
    /// Whether openSU's own Steam runs in its Gamescope, which the shell guards the pads and
    /// the focus against (Managed and Isolated).
    [[nodiscard]] bool guardsSteam() const noexcept {
        return current().steam == settings::SteamUse::Managed ||
               current().steam == settings::SteamUse::Isolated;
    }

  private:
    Preferences& preferences_;
    bool loginSession_;
    /// The Steam modes the build's client has.
    std::vector<settings::SteamMode> built_;
    bool fumaroleCarried_;
    observe::Observable<settings::Integrations> current_;
};

} // namespace opensu::app
