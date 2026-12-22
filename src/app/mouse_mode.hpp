// mouse_mode — whether a game plays with the mouse preset (`input::mouseGamePreset`) over its
// mapping: as the player chose by hand for as long as the game runs, else on while its setup window
// is in front, else as its mapping has it.
// Off by hand, what the mapping makes the mouse is itself. The gyro mouse is no part of it.
#pragma once

#include <map>
#include <string>

#include "input/button_map.hpp"

namespace opensu::app {

class MouseMode {
  public:
    /// The player turned it on or off for game `id`.
    void choose(const std::string& id, bool on);
    /// Game `id` starts anew, with no choice made.
    void forget(const std::string& id);
    /// Game `id` shows its setup window, or no game does when empty. Whether that changed.
    bool showSetup(const std::string& id);
    /// Whether game `id`, whose mapping is `map`, has a stick as its mouse.
    [[nodiscard]] bool on(const std::string& id, const input::ButtonMap& map) const;
    /// `map` as game `id` plays with it.
    [[nodiscard]] input::ButtonMap applied(const std::string& id, input::ButtonMap map) const;

  private:
    std::map<std::string, bool> chosen_;
    /// The game whose setup window is in front.
    std::string setup_;
};

} // namespace opensu::app
