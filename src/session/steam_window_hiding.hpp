// steam_window_hiding — asks Painted Wall's Gamescope fork to leave Steam's own client windows out
// of focus, the composite and GAMESCOPE_FOCUSABLE_WINDOWS, through GAMESCOPE_HIDE_STEAM_CLIENT
// (CARDINAL 0/1) on the root. Steam's windows are told apart by the fork (`steam` and
// `steamwebhelper` processes, app id 769, STEAM_BIGPICTURE); the games Steam starts still show.
#pragma once

#include "root_properties.hpp"

namespace paintedwall::session {

class SteamWindowHiding {
  public:
    /// Opens a connection to the X display Painted Wall's window lives on.
    /// Throws std::runtime_error when the display cannot be opened.
    /// On the Gamescope of X display `display`, where Steam runs.
    explicit SteamWindowHiding(const std::string& display);

    void hide(bool hides);

  private:
    RootProperties root_;
};

} // namespace paintedwall::session
