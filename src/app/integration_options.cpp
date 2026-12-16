#include "integration_options.hpp"

#include <array>

#include "library/cli_stores.hpp"
#include "steam/client_modes.hpp"

namespace opensu::app {
namespace {

constexpr std::array entries{
    IntegrationEntry{"steam", "Steam", "Steam games, through fumarole or the Steam client",
                     "Set up Steam"},
    IntegrationEntry{"epic", "Epic Games", "Epic games through legendary, with a sign-in",
                     "Set up Epic"},
    IntegrationEntry{"gog", "GOG", "GOG games through gogdl, with a sign-in", "Set up GOG"},
    IntegrationEntry{"emulators", "Standalone emulators",
                     "Finds and downloads PCSX2, Dolphin, more", "Set up emulators"},
    IntegrationEntry{"plugins", "Lua plugins", "Play time and extras from Lua plugins",
                     "Set up plugins"},
    IntegrationEntry{"lan", "LAN",
                     "Finds other " OPENSU_DISPLAY_NAME "s"
                     " here and lists their games",
                     "Set up LAN"},
};

} // namespace

std::vector<IntegrationEntry> integrationEntries() {
    std::vector<IntegrationEntry> offered;
    for (const IntegrationEntry& entry : entries) {
        const bool served = entry.id == "steam" ? !steam::clientModes().empty()
                            : entry.id == "epic" || entry.id == "gog" ? library::cliStoresRun()
                                                                      : true;
        if (served) {
            offered.push_back(entry);
        }
    }
    return offered;
}

std::string_view steamModeNote(settings::SteamMode mode) noexcept {
    switch (mode) {
    case settings::SteamMode::Managed:
        return OPENSU_DISPLAY_NAME "'s own Steam, ended with " OPENSU_DISPLAY_NAME;
    case settings::SteamMode::Isolated:
        return OPENSU_DISPLAY_NAME "'s own Steam, kept off the desktop";
    case settings::SteamMode::Normal:
        break;
    }
    return "Your desktop Steam, left as it is";
}

std::string_view integrationOf(library::Source source) noexcept {
    switch (source) {
    case library::Source::Steam:
        return "steam";
    case library::Source::Epic:
        return "epic";
    case library::Source::Gog:
        return "gog";
    case library::Source::Remote:
        return "lan";
    case library::Source::Rom:
    case library::Source::Own:
        return {};
    }
    return {};
}

bool* switchOf(settings::IntegrationChoices& choices, std::string_view id) noexcept {
    if (id == "steam") {
        return &choices.steam;
    }
    if (id == "epic") {
        return &choices.epic;
    }
    if (id == "gog") {
        return &choices.gog;
    }
    if (id == "emulators") {
        return &choices.emulators;
    }
    if (id == "plugins") {
        return &choices.plugins;
    }
    if (id == "lan") {
        return &choices.lan;
    }
    return nullptr;
}

bool switchOf(const settings::IntegrationChoices& choices, std::string_view id) noexcept {
    settings::IntegrationChoices copy = choices;
    const bool* on = switchOf(copy, id);
    return on != nullptr && *on;
}

} // namespace opensu::app
