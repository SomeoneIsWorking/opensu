// mapping_scopes — every button mapping the player keeps, one per setting layer
// (`settings::Layer`), and what applies to a game: like any layered setting, each button, stick and
// chord comes from the first of the game's own layer, its emulator's (every game an emulator runs
// shares that one), its system's and the global one that sets it, else the button sends itself.
// Also the Steam Input switch, global and per game: while Steam Input has a game, no mapping
// applies to it, and the game's own mapping cannot be changed.
#pragma once

#include <map>
#include <optional>
#include <span>
#include <string>

#include "button_map.hpp"
#include "settings/setting_layers.hpp"

namespace opensu::input {

class MappingScopes {
  public:
    /// The mapping kept at `layer`, or null when it keeps none.
    [[nodiscard]] const ButtonMap* at(const settings::Layer& layer) const;
    /// Keeps `map` at `layer`.
    void set(const settings::Layer& layer, ButtonMap map);
    /// Keeps nothing at `layer`, so the layer under it applies.
    void clear(const settings::Layer& layer);

    /// `levels`, the most specific first, laid over each other, the chords that take one away
    /// (`removes`) kept.
    [[nodiscard]] ButtonMap merged(std::span<const settings::Layer> levels) const;
    /// The first of `levels` that sets `button`, or nothing when it sends itself.
    [[nodiscard]] std::optional<settings::Layer> sourceOf(std::span<const settings::Layer> levels,
                                                          gamepad::Button button) const;
    /// The first of `levels` that sets `stick`, or nothing when it is itself.
    [[nodiscard]] std::optional<settings::Layer> sourceOf(std::span<const settings::Layer> levels,
                                                          gamepad::Stick stick) const;
    /// The first of `levels` that keeps `chord`, or nothing.
    [[nodiscard]] std::optional<settings::Layer> sourceOf(std::span<const settings::Layer> levels,
                                                          const PadChord& chord) const;
    /// The mapping that applies to `keys`; empty while Steam Input has the game.
    [[nodiscard]] ButtonMap resolve(const settings::LayerKeys& keys) const;

    [[nodiscard]] bool steamInputGlobal() const noexcept {
        return steamInputGlobal_;
    }
    void setSteamInputGlobal(bool on) noexcept {
        steamInputGlobal_ = on;
    }
    /// The game's own Steam Input choice, or nothing when the global one applies.
    [[nodiscard]] std::optional<bool> steamInputOf(const std::string& game) const;
    void setSteamInput(const std::string& game, std::optional<bool> on);
    /// Whether Steam Input has the game: its own choice, else the global one.
    [[nodiscard]] bool steamInput(const std::string& game) const;

    /// Whether game `id` keeps a mapping or a Steam Input choice.
    [[nodiscard]] bool holdsGame(const std::string& id) const;
    /// Gives game `to` what game `from` keeps.
    void copyGame(const std::string& from, const std::string& to);

    /// Every layer that keeps a mapping.
    [[nodiscard]] const std::map<settings::Layer, ButtonMap>& maps() const noexcept {
        return maps_;
    }
    [[nodiscard]] const std::map<std::string, bool>& steamInputGames() const noexcept {
        return steamInputGames_;
    }

    bool operator==(const MappingScopes&) const = default;

  private:
    std::map<settings::Layer, ButtonMap> maps_;
    bool steamInputGlobal_{false};
    std::map<std::string, bool> steamInputGames_;
};

} // namespace opensu::input
