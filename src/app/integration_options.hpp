// integration_options — the opt-in integrations as the player reads them, in the order Library's
// Add page lists them: what each does and needs, and which switch of `settings::IntegrationChoices`
// it is.
#pragma once

#include <string_view>
#include <vector>

#include "library/game.hpp"
#include "settings/integrations.hpp"

namespace opensu::app {

struct IntegrationEntry {
    std::string_view id;
    std::string_view label;
    /// What it does and what it needs, in one line.
    std::string_view note;
    /// Its Set up tile's name in Library, short enough for a tile.
    std::string_view tile;
};

/// Whether this build runs the plugin Epic's games come through.
[[nodiscard]] bool epicRuns() noexcept;

/// Steam, Epic, GOG, standalone emulators, Lua plugins, the LAN: those this build can serve (Steam
/// when `steamOffered` (`IntegrationsInForce::steamOffered`), Epic where `epicRuns`, GOG where its
/// command-line client runs).
[[nodiscard]] std::vector<IntegrationEntry> integrationEntries(bool steamOffered);

/// What Steam mode `mode` means for the player, in one line.
[[nodiscard]] std::string_view steamModeNote(settings::SteamMode mode) noexcept;

/// The entry whose integration lists `source`'s games: "steam", "epic", "gog", "lan"; empty for a
/// source that is always on.
[[nodiscard]] std::string_view integrationOf(library::Source source) noexcept;

/// The switch of `choices` the entry `id` is, or null for no entry.
[[nodiscard]] bool* switchOf(settings::IntegrationChoices& choices, std::string_view id) noexcept;
[[nodiscard]] bool switchOf(const settings::IntegrationChoices& choices,
                            std::string_view id) noexcept;

} // namespace opensu::app
