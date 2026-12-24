#include "integrations_in_force.hpp"

#include "lucent/log.h"
#include "steam/client_modes.hpp"

namespace opensu::app {
namespace {

settings::SteamMode settingOf(steam::Client::Mode mode) noexcept {
    switch (mode) {
    case steam::Client::Mode::Managed:
        return settings::SteamMode::Managed;
    case steam::Client::Mode::Isolated:
        return settings::SteamMode::Isolated;
    case steam::Client::Mode::Normal:
        break;
    }
    return settings::SteamMode::Normal;
}

std::vector<settings::SteamMode> builtModes() {
    std::vector<settings::SteamMode> built;
    for (const steam::Client::Mode mode : steam::clientModes()) {
        built.push_back(settingOf(mode));
    }
    return built;
}

} // namespace

IntegrationsInForce::IntegrationsInForce(Preferences& preferences, bool loginSession,
                                         const std::function<bool()>& fumaroleInUse,
                                         const std::function<bool()>& steamInstalled,
                                         bool fumaroleCarried)
    : preferences_{preferences}, loginSession_{loginSession}, built_{builtModes()},
      fumaroleCarried_{fumaroleCarried} {
    settings::IntegrationChoices& choices = preferences_.values().integrations;
    if (!choices.steamKind && (!choices.steam || !steamInstalled()) && fumaroleInUse()) {
        choices.steam = true;
        choices.steamKind = settings::SteamKind::Fumarole;
        preferences_.save();
        lucent::info("integrations", "fumarole is in use here; Steam is now added through it");
    }
    current_.set(settings::Integrations::inForce(choices, loginSession_, built_));
}

bool IntegrationsInForce::choose(const settings::IntegrationChoices& choices) {
    preferences_.values().integrations = choices;
    preferences_.save();
    const settings::Integrations next =
        settings::Integrations::inForce(preferences_.values().integrations, loginSession_, built_);
    if (next == current()) {
        return false;
    }
    current_.set(next);
    lucent::info("integrations",
                 "in force: steam={} steamPads={} epic={} gog={} emulators={} plugins={}",
                 settings::label(current().steam), settings::key(current().steamPads),
                 current().epic, current().gog, current().emulators, current().plugins);
    return true;
}

library::CatalogStores IntegrationsInForce::catalogStores() const noexcept {
    const bool steam = current().lists(library::Source::Steam);
    return library::CatalogStores{.steam = steam,
                                  .fumarole = current().steam == settings::SteamUse::Fumarole,
                                  .epic = current().lists(library::Source::Epic),
                                  .gog = current().lists(library::Source::Gog),
                                  .standaloneEmulators = current().emulators,
                                  .lan = current().lists(library::Source::Remote)};
}

std::optional<steam::Client::Mode> IntegrationsInForce::steamMode() const noexcept {
    switch (current().steam) {
    case settings::SteamUse::Normal:
        return steam::Client::Mode::Normal;
    case settings::SteamUse::Managed:
        return steam::Client::Mode::Managed;
    case settings::SteamUse::Isolated:
        return steam::Client::Mode::Isolated;
    case settings::SteamUse::Fumarole:
    case settings::SteamUse::Off:
        break;
    }
    return std::nullopt;
}

} // namespace opensu::app
