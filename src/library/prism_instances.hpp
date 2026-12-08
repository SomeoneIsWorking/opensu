// prism_instances — Minecraft instances of the player's Prism Launcher as games: the fork's
// controller entry (`org.prismlauncher.PrismLauncher.Gamepad.desktop`, "Prism Launcher
// (Controller)") lists them with `--list-instances` and starts one with `--gamepad --launch <id>`.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "own_games.hpp"

namespace paintedwall::library::prism {

/// One instance as Prism's `--list-instances` names it.
struct Instance {
    std::string id;
    std::string name;
    /// Its icon file; empty for an icon built into Prism.
    std::string icon;
};

/// Whether `entry` is Prism's controller entry.
[[nodiscard]] bool isShelf(const own::Entry& entry);

/// The instances in `--list-instances`' JSON line; nothing when it is no such line.
[[nodiscard]] std::optional<std::vector<Instance>> parseInstances(std::string_view json);

/// One game per instance, each started by `shelf`'s command with `--launch <id>`, found where
/// `shelf` is.
[[nodiscard]] std::vector<own::Entry> gamesOf(const own::Entry& shelf,
                                              const std::vector<Instance>& instances);

/// The instances Prism lists through `shelf`'s command with `--list-instances` in place of
/// `--gamepad`; none, logged, when Prism cannot list them.
[[nodiscard]] std::vector<Instance> listInstances(const own::Entry& shelf);

} // namespace paintedwall::library::prism
