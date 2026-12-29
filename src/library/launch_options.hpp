// launch_options — the options a player gives a game's command, kept as they typed them at the
// game's setting layer and added to whatever starts that copy. They read as Steam's launch options
// do: words split as a shell splits them, and `NAME=value ... %command% ...` sets variables before
// the game's own arguments.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "game.hpp"
#include "settings/setting_layers.hpp"

namespace opensu::library {

/// The key the options are kept under at the layer of the copy they start (`Game::id`).
inline constexpr std::string_view launchOptionsKey = "launchOptions";

struct LaunchOptions {
    /// "NAME=value" pairs.
    std::vector<std::string> environment;
    std::vector<std::string> arguments;

    bool operator==(const LaunchOptions&) const = default;
};

/// The setting key of the way a copy starts when its store has several, kept at the game's own
/// layer; without it the player is asked.
inline constexpr std::string_view startsByKey = "startsBy";

/// `text` as options, or nothing with `refusal` saying why it cannot be used.
[[nodiscard]] std::optional<LaunchOptions> readLaunchOptions(std::string_view text,
                                                             std::string& refusal);

/// Whether options can be given to how `game` starts: an installed store game or one of the
/// player's own started by its file here, not a ROM, whose emulator has its own settings.
[[nodiscard]] bool takesLaunchOptions(const Game& game);

/// The options kept for `game`; empty for none.
[[nodiscard]] std::string launchOptionsOf(const settings::SettingLayers& layers, const Game& game);

/// Adds `options` to `game`'s command and environment.
void addLaunchOptions(const LaunchOptions& options, Game& game);

/// Keeps `text` as `game`'s launch options, empty for none; what can't be used is kept from the layers and
/// returned as the reason.
[[nodiscard]] std::optional<std::string> keepLaunchOptions(settings::SettingLayers& layers,
                                                           const Game& game, std::string_view text);

/// Makes `game`'s command, a store tool's `launch <what> ...`, start it by `route`.
void startBy(const StartRoute& route, Game& game);

/// The one of `game`'s ways to start kept for it, or null to ask: none is kept, or its store has
/// changed that one since.
[[nodiscard]] const StartRoute* routeKept(const settings::SettingLayers& layers, const Game& game);

/// Keeps `route` as the way `game` starts, or null to ask at each start.
void keepRoute(settings::SettingLayers& layers, const Game& game, const StartRoute* route);

} // namespace opensu::library
